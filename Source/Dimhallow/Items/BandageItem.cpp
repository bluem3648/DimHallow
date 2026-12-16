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
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_bandage.T_Icon_bandage"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Wrap(TEXT("/Game/Audio/Items/Medkit_Bandage.Medkit_Bandage"));
	if (Wrap.Succeeded()) WrapSound = Wrap.Object;

	bFixedInView = false;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(-3.0f, 0.0f, -1.0f);
	HandGripRotation = FRotator(0.0f, 90.0f, 0.0f);
	HandFingerCurl = 55.0f;
	HandThumbCurl = 30.0f;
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
