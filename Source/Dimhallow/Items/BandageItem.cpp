#include "Items/BandageItem.h"
#include "DimhallowCharacter.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Inventory/InventoryComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

ABandageItem::ABandageItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupBandage", "붕대 줍기");
	DisplayName = NSLOCTEXT("Item", "Bandage", "붕대");

	// 둥글게 말린 붕대. 롤의 축이 Z이고 피벗이 가운데입니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Bandage/SM_Item_Bandage.SM_Item_Bandage"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	// 손에 쥐었을 때 주먹 위아래로 삐져나오도록 롤을 길게 늘립니다(10cm -> 18cm)
	ItemMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.8f));
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_bandage.T_Icon_bandage"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Wrap(TEXT("/Game/Audio/Items/Medkit_Bandage.Medkit_Bandage"));
	if (Wrap.Succeeded()) WrapSound = Wrap.Object;

	bFixedInView = false;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(-3.8f, 0.0f, -3.8f);
	HandGripRotation = FRotator(0.0f, 90.0f, 0.0f);
	HandFingerCurl = 55.0f;
	// 손가락 마디마다 따로 굽혀 둥근 병(붕대 뭉치) 둘레를 감쌉니다. 손목 각도는 그대로 둡니다. 새끼손가락 쪽일수록 조금 더 굽습니다
	HandFingerJointCurls = { FVector(24.0f, 48.0f, 34.0f), FVector(26.0f, 50.0f, 35.0f), FVector(29.0f, 52.0f, 37.0f), FVector(32.0f, 55.0f, 39.0f) };
	// 3인칭 몸의 손은 1인칭 팔보다 손바닥이 옆에 있어 아이템을 손 안쪽으로 옮깁니다
	ThirdPersonGripShift = FVector(-1.0f, 4.5f, 0.0f);
	HandThumbCurl = 10.0f;
}

void ABandageItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABandageItem, bWrapping);
	DOREPLIFETIME(ABandageItem, WrapStartTime);
}

FText ABandageItem::GetSlotLabel() const
{
	return bWrapping ? FText::Format(NSLOCTEXT("Item", "BandageWrapping", "{0} (감는 중)"), DisplayName) : DisplayName;
}

double ABandageItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float ABandageItem::GetWrapProgress() const
{
	return bWrapping ? FMath::Clamp(float((GetServerTime() - WrapStartTime) / WrapDuration), 0.0f, 1.0f) : 0.0f;
}

bool ABandageItem::GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const
{
	if (!bWrapping) return false;
	// 몸 앞으로 내려 와서 손목을 돌리며 빙글빙글 감습니다
	const float Time = static_cast<float>(GetServerTime() - WrapStartTime);
	const float Progress = GetWrapProgress();
	const float In = FMath::SmoothStep(0.0f, 0.12f, Progress) * (1.0f - FMath::SmoothStep(0.92f, 1.0f, Progress));
	const float Angle = Time * WrapCirclesPerSecond * UE_TWO_PI;
	OutShift = (WrapHandShift + FVector(0.0f, FMath::Cos(Angle), FMath::Sin(Angle)) * WrapCircleRadius) * In;
	OutTilt = FRotator(0.0f, 15.0f * In, WrapWristRoll * FMath::Sin(Angle) * In);
	return true;
}

void ABandageItem::StartUse()
{
	if (bWrapping) return;
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	const UHealthComponent* Health = Player ? Player->FindComponentByClass<UHealthComponent>() : nullptr;
	// 다치지 않았으면 감지 않습니다(아깝게 버리지 않도록)
	if (!Health || Health->IsDead() || Health->GetCurrentHealth() >= Health->GetMaxHealth()) return;
	bWrapping = true;
	WrapStartTime = GetServerTime();
	ForceNetUpdate();
	UpdateWrapSound();
	GetWorldTimerManager().SetTimer(WrapTimer, this, &ABandageItem::FinishWrap, WrapDuration, false);
}

void ABandageItem::StopUse()
{
	// 끝까지 누르지 않으면 붕대는 그대로 남습니다
	GetWorldTimerManager().ClearTimer(WrapTimer);
	if (!bWrapping) return;
	bWrapping = false;
	ForceNetUpdate();
	UpdateWrapSound();
}

void ABandageItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(WrapTimer);
	// 다 쓴 붕대가 사라지면 클라이언트에서는 OnRep이 오지 않을 수 있으므로 여기서 소리를 끕니다
	if (WrapAudio)
	{
		WrapAudio->Stop();
		WrapAudio->DestroyComponent();
		WrapAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ABandageItem::FinishWrap()
{
	bWrapping = false;
	UpdateWrapSound();
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	UHealthComponent* Health = Player ? Player->FindComponentByClass<UHealthComponent>() : nullptr;
	if (!Health || !CanHolderUse() || !Health->Heal(HealAmount))
	{
		ForceNetUpdate();
		return;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Bandage][Server] %s healed to %.0f"), *Player->GetName(), Health->GetCurrentHealth());
	if (UInventoryComponent* Inventory = Player->GetInventory()) Inventory->RemoveItem(this);
	Destroy();
}

void ABandageItem::OnRep_Wrapping()
{
	UpdateWrapSound();
}

void ABandageItem::UpdateWrapSound()
{
	if (GetNetMode() == NM_DedicatedServer || !WrapSound) return;
	if (bWrapping && Holder)
	{
		if (!WrapAudio)
		{
			USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
			Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
			WrapAudio = UGameplayStatics::SpawnSoundAttached(WrapSound, Holder->GetRootComponent(), NAME_None,
				FVector(0, 0, 40), EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, Attenuation, nullptr, false);
		}
		else if (!WrapAudio->IsPlaying())
		{
			WrapAudio->Play();
		}
	}
	else if (WrapAudio)
	{
		WrapAudio->Stop();
		WrapAudio->DestroyComponent();
		WrapAudio = nullptr;
	}
}
