#include "Items/MedkitItem.h"
#include "DimhallowCharacter.h"
#include "Interaction/ExitGateActor.h"
#include "Inventory/InventoryComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

AMedkitItem::AMedkitItem()
{
	// 바닥에서 물리로 움직일 때의 무게(구급상자)
	ItemMassKg = 2.5f;
	InteractionText = NSLOCTEXT("Item", "PickupMedkit", "구급상자 줍기");
	DisplayName = NSLOCTEXT("Item", "Medkit", "구급상자");

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultBandage(TEXT("/Game/Audio/Items/Medkit_Bandage.Medkit_Bandage"));
	if (DefaultBandage.Succeeded()) BandageSound = DefaultBandage.Object;
}

void AMedkitItem::OnRep_ReviveTarget()
{
	UpdateBandageSound();
}

void AMedkitItem::UpdateBandageSound()
{
	if (GetNetMode() == NM_DedicatedServer || !BandageSound) return;
	if (ReviveTarget && Holder)
	{
		// 치료하는 사람 머리 쪽에서 붕대 감는 소리를 반복합니다. 손에 든 아이템은 숨겨져 있어도 소리는 납니다.
		if (!BandageAudio)
		{
			USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
			Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
			BandageAudio = UGameplayStatics::SpawnSoundAttached(BandageSound, Holder->GetRootComponent(), NAME_None,
				FVector(0, 0, 60), EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, Attenuation, nullptr, false);
		}
		else if (!BandageAudio->IsPlaying())
		{
			BandageAudio->Play();
		}
	}
	else if (BandageAudio)
	{
		BandageAudio->Stop();
		BandageAudio->DestroyComponent();
		BandageAudio = nullptr;
	}
}

void AMedkitItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMedkitItem, ReviveTarget);
	DOREPLIFETIME(AMedkitItem, ReviveStartTime);
}

FText AMedkitItem::GetSlotLabel() const
{
	return ReviveTarget
		? FText::Format(NSLOCTEXT("Item", "MedkitReviving", "{0} (치료 중)"), GetLeveledName())
		: GetLeveledName();
}

float AMedkitItem::GetReviveProgress() const
{
	if (!ReviveTarget) return 0.0f;
	return FMath::Clamp(float((GetServerTime() - ReviveStartTime) / GetReviveDuration()), 0.0f, 1.0f);
}

double AMedkitItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

ADimhallowCharacter* AMedkitItem::FindReviveTarget() const
{
	ADimhallowCharacter* Healer = Cast<ADimhallowCharacter>(Holder);
	if (!Healer) return nullptr;
	// 탈출 리프트가 출발하면 더는 살릴 수 없습니다
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0) return nullptr;
	// 기절한 사람은 자기 자신에게만 씁니다
	if (Healer->CanReviveSelf()) return Healer;
	if (Healer->IsOutOfPlay()) return nullptr;

	// 클라이언트가 보낸 방향을 쓰지 않고 그 컴퓨터가 아는 소유자의 시점과 조준 방향을 씁니다.
	const FVector Eye = Healer->GetPawnViewLocation();
	const FVector Aim = Healer->GetBaseAimRotation().Vector();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ReviveAngle));

	// 조준선에 가장 가까운 기절한 동료를 고릅니다.
	ADimhallowCharacter* Best = nullptr;
	float BestDot = MinDot;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Other = *It;
		// 완전히 죽은 사람은 구급상자로 살릴 수 없습니다(교회 제단). 잡히면 헛되이 치료하거나 옆의 기절한 동료를 가립니다.
		if (Other == Healer || !Other->IsDowned() || Other->IsDead() || Other->IsActorBeingDestroyed() || !IsInReach(Other)) continue;
		const float Dot = FVector::DotProduct(Aim, (Other->GetActorLocation() - Eye).GetSafeNormal());
		if (Dot >= BestDot)
		{
			BestDot = Dot;
			Best = Other;
		}
	}
	return Best;
}

bool AMedkitItem::IsInReach(const ADimhallowCharacter* Target) const
{
	if (!Holder || !IsValid(Target)) return false;
	if (Target == Holder) return true;
	if (FVector::Dist(Holder->GetActorLocation(), Target->GetActorLocation()) > ReviveDistance) return false;

	// 벽 너머의 동료는 치료할 수 없습니다. 두 플레이어와 구급상자 자신은 검사에서 뺍니다.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MedkitReach), false, Holder);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Holder->GetPawnViewLocation(), Target->GetActorLocation(), ECC_Visibility, Params);
}

void AMedkitItem::StartUse()
{
	if (ReviveTarget) return;
	ADimhallowCharacter* Target = FindReviveTarget();
	if (!Target) return;

	ReviveTarget = Target;
	ReviveStartTime = GetServerTime();
	GetWorldTimerManager().SetTimer(ReviveCheckTimer, this, &AMedkitItem::TickRevive, ReviveCheckInterval, true);
	ForceNetUpdate();
	UpdateBandageSound();

	UE_LOG(LogDimhallow, Log, TEXT("[Medkit][Server] %s started reviving %s"), *GetNameSafe(Holder), *Target->GetName());
}

void AMedkitItem::StopUse()
{
	CancelRevive();
}

void AMedkitItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	// 다 쓴 구급상자가 사라지면 클라이언트에서는 OnRep이 오지 않을 수 있으므로 여기서 소리를 끕니다.
	if (BandageAudio)
	{
		BandageAudio->Stop();
		BandageAudio->DestroyComponent();
		BandageAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AMedkitItem::TickRevive()
{
	if (!ReviveTarget) return;

	// 치료하는 쪽이 기절·탈출했거나 메뉴를 열었거나, 대상이 이미 일어났거나 죽었거나 멀어지거나, 탈출 리프트가 출발하면 중단합니다.
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0 || !CanHolderUse() || !ReviveTarget->IsDowned() || ReviveTarget->IsDead() || ReviveTarget->IsActorBeingDestroyed() || !IsInReach(ReviveTarget))
	{
		CancelRevive();
		return;
	}

	if (GetServerTime() - ReviveStartTime >= GetReviveDuration()) FinishRevive();
}

void AMedkitItem::CancelRevive()
{
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	if (!ReviveTarget) return;

	UE_LOG(LogDimhallow, Log, TEXT("[Medkit][Server] %s stopped reviving %s"), *GetNameSafe(Holder), *GetNameSafe(ReviveTarget));
	ReviveTarget = nullptr;
	ForceNetUpdate();
	UpdateBandageSound();
}

void AMedkitItem::FinishRevive()
{
	ADimhallowCharacter* Target = ReviveTarget;
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	ReviveTarget = nullptr;
	UpdateBandageSound();
	if (!Target->ReviveOnServer())
	{
		ForceNetUpdate();
		return;
	}

	UE_LOG(LogDimhallow, Log, TEXT("[Medkit][Server] %s revived %s"), *GetNameSafe(Holder), *Target->GetName());

	// 한 번 쓰면 사라집니다. 슬롯을 비운 뒤 액터를 제거합니다.
	if (UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr)
	{
		Inventory->RemoveItem(this);
	}
	Destroy();
}
