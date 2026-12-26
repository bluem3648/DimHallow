#include "Items/ItemBase.h"
#include "Interaction/ShoppingCartActor.h"
#include "MapGen/StartLiftActor.h"
#include "DimhallowCharacter.h"
#include "Interaction/ElectricArcComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Dimhallow.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"

AItemBase::AItemBase()
{
	PrimaryActorTick.bCanEverTick = false;

	// 서버가 줍기·버리기·사용 상태를 결정하고 모든 클라이언트에 전달합니다.
	bReplicates = true;

	// 버린 위치가 클라이언트에도 반영되도록 이동을 복제합니다.
	SetReplicateMovement(true);

	// 모양과 대상 탐지용 충돌을 담당합니다.
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	SetRootComponent(ItemMesh);

	// 바닥에서는 물리로 떨어지고 굴러서 땅·구조물·다른 아이템에 부딪힙니다. 줍기 시선(Visibility)도 막습니다.
	// 캐릭터 이동은 막지 않고 겹치기만 해서, 걸어가는 사람이 발로 차서 밀어냅니다.
	// 물체 종류가 PhysicsBody라 WorldStatic만 찾는 바닥·벽 검사에는 걸리지 않습니다.
	ItemMesh->SetCollisionObjectType(ECC_PhysicsBody);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	ItemMesh->SetGenerateOverlapEvents(true);
	// 잠든 몸이 차이거나 부딪혀 깨어나는 것을 알아야 네트워크 휴면을 풀 수 있습니다
	ItemMesh->BodyInstance.bGenerateWakeEvents = true;
	// 열쇠 카드·동전처럼 얇은 것이 떨어지면서 바닥을 뚫지 않게 합니다
	ItemMesh->BodyInstance.bUseCCD = true;
	// 바닥 자갈·흙 데칼이 위에서 투사되므로, 바닥에 놓인 아이템에 바닥 무늬가 찍히지 않게 데칼을 받지 않습니다
	ItemMesh->SetReceivesDecals(false);

	InteractionText = NSLOCTEXT("Interaction", "PickupPrompt", "줍기");
	DisplayName = NSLOCTEXT("Inventory", "TestItem", "테스트 아이템");

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPickup(TEXT("/Game/Audio/Interaction/Item_Pickup.Item_Pickup"));
	if (DefaultPickup.Succeeded()) PickupSound = DefaultPickup.Object;

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLandLight(TEXT("/Game/Audio/Items/Item_LandLight.Item_LandLight"));
	if (DefaultLandLight.Succeeded()) LandingLightSound = DefaultLandLight.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLandHeavy(TEXT("/Game/Audio/Items/Item_LandHeavy.Item_LandHeavy"));
	if (DefaultLandHeavy.Succeeded()) LandingHeavySound = DefaultLandHeavy.Object;

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultCrackleSound(TEXT("/Game/Audio/Module/Shock_Crackle_Loop.Shock_Crackle_Loop"));
	if (DefaultCrackleSound.Succeeded()) ShockCrackleSound = DefaultCrackleSound.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPop(TEXT("/Game/Audio/Module/Shock_Pop.Shock_Pop"));
	if (DefaultPop.Succeeded()) ShockPopSound = DefaultPop.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultDead(TEXT("/Game/Audio/Module/Shock_DeadClick.Shock_DeadClick"));
	if (DefaultDead.Succeeded()) ShortedUseSound = DefaultDead.Object;
}

void AItemBase::ShockOnServer(float WarningTime, float ShortedTime)
{
	if (!HasAuthority() || !CanBeShocked()) return;
	UE_LOG(LogDimhallow, Log, TEXT("[Shock][Server] %s of %s crackles"), *GetName(), *GetNameSafe(Holder));
	SetShock(EItemShock::Warning);
	GetWorldTimerManager().SetTimer(ShockTimer, FTimerDelegate::CreateWeakLambda(this, [this, ShortedTime]()
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shock][Server] %s shorted for %.1f s"), *GetName(), ShortedTime);
		// 쓰던 중이면 끝냅니다. 예: 무전기 송신
		if (bEquipped) StopUse();
		SetShock(EItemShock::Shorted);
		GetWorldTimerManager().SetTimer(ShockTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UE_LOG(LogDimhallow, Log, TEXT("[Shock][Server] %s works again"), *GetName());
			SetShock(EItemShock::None);
		}), FMath::Max(ShortedTime, 0.01f), false);
	}), FMath::Max(WarningTime, 0.01f), false);
}

void AItemBase::SetShock(EItemShock NewShock)
{
	if (!HasAuthority() || Shock == NewShock) return;
	Shock = NewShock;
	// 리슨 서버 방장 화면에는 OnRep이 호출되지 않습니다
	OnRep_Shock();
	ForceNetUpdate();
}

void AItemBase::OnRep_Shock()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (CrackleEffect) { CrackleEffect->DestroyComponent(); CrackleEffect = nullptr; }
		if (CrackleAudio) { CrackleAudio->Stop(); CrackleAudio = nullptr; }
		GetWorldTimerManager().ClearTimer(ShortedCrackleTimer);

		const FVector Location = Holder ? Holder->GetPawnViewLocation() : GetActorLocation();
		USceneComponent* Parent = Holder && Holder->GetRootComponent() ? Holder->GetRootComponent() : ItemMesh.Get();
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
		if (Shock == EItemShock::Warning)
		{
			CrackleEffect = DrawArcs(0.0f);
			if (ShockCrackleSound) CrackleAudio = UGameplayStatics::SpawnSoundAttached(ShockCrackleSound, Parent, NAME_None, Location, EAttachLocation::KeepWorldPosition,
				true, 0.7f, 1.0f, 0.0f, Attenuation);
		}
		else if (Shock == EItemShock::Shorted)
		{
			DrawArcs(0.35f);
			if (ShockPopSound) UGameplayStatics::SpawnSoundAtLocation(this, ShockPopSound, Location, FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, Attenuation);
			GetWorldTimerManager().SetTimer(ShortedCrackleTimer, this, &AItemBase::CrackleWhileShorted, FMath::FRandRange(1.5f, 4.0f), false);
		}
	}
	OnShockChanged();
}

void AItemBase::CrackleWhileShorted()
{
	if (Shock != EItemShock::Shorted) return;
	DrawArcs(FMath::FRandRange(0.15f, 0.5f));
	GetWorldTimerManager().SetTimer(ShortedCrackleTimer, this, &AItemBase::CrackleWhileShorted, FMath::FRandRange(1.5f, 4.0f), false);
}

UElectricArcComponent* AItemBase::DrawArcs(float Duration)
{
	// 손에 든 모습은 캐릭터가 그리는 메시이고, 내 화면과 남의 화면에서 서로 다릅니다
	USceneComponent* Parent = ItemMesh;
	const ADimhallowCharacter* Character = Cast<ADimhallowCharacter>(Holder);
	if (Character && bEquipped)
		Parent = Character->IsViewedInFirstPersonHere() ? Character->GetLocalHeldMesh() : Character->GetThirdPersonHeldMesh();
	else if (Holder)
		// 다른 칸에 넣어 둔 아이템은 허리춤에서 지직거립니다
		return UElectricArcComponent::Spawn(this, Holder->GetRootComponent(), FBox::BuildAABB(FVector(16.0f, 22.0f, -5.0f), FVector(5.0f, 5.0f, 8.0f)), ShockArcWidth, 250.0f, Duration);

	const UStaticMeshComponent* Shown = Cast<UStaticMeshComponent>(Parent);
	const UStaticMesh* Mesh = Shown ? Shown->GetStaticMesh() : nullptr;
	return UElectricArcComponent::Spawn(this, Parent, Mesh ? Mesh->GetBoundingBox() : FBox::BuildAABB(FVector::ZeroVector, FVector(6.0f)), ShockArcWidth, 250.0f, Duration);
}

void AItemBase::SetUpgradeLevel(int32 NewLevel)
{
	if (!HasAuthority()) return;
	UpgradeLevel = FMath::Clamp(NewLevel, 1, GetMaxUpgradeLevel());
	OnUpgradeChanged();
	ForceNetUpdate();
}

void AItemBase::SetStackCount(int32 Count)
{
	if (!HasAuthority()) return;
	StackCount = FMath::Clamp(Count, 1, MaxStack);
	OnRep_StackCount();
	ForceNetUpdate();
}

bool AItemBase::ConsumeOneFromStack()
{
	if (!HasAuthority() || StackCount <= 1) return false;
	SetStackCount(StackCount - 1);
	return true;
}

void AItemBase::OnRep_StackCount()
{
	if (const APawn* Pawn = GetHolder())
		if (UInventoryComponent* Inventory = Pawn->FindComponentByClass<UInventoryComponent>())
			Inventory->OnInventoryChanged.Broadcast();
}

FText AItemBase::WithStackLabel(const FText& Label) const
{
	return StackCount > 1 ? FText::Format(NSLOCTEXT("Item", "StackLabel", "{0} ({1})"), Label, FText::AsNumber(StackCount)) : Label;
}

void AItemBase::OnRep_UpgradeLevel()
{
	OnUpgradeChanged();
}

float AItemBase::ForUpgrade(const TArray<float>& PerLevel) const
{
	return PerLevel.Num() > 0 ? PerLevel[FMath::Clamp(UpgradeLevel - 1, 0, PerLevel.Num() - 1)] : 1.0f;
}

FText AItemBase::GetLeveledName() const
{
	return UpgradeLevel > 1 ? FText::Format(NSLOCTEXT("Item", "LeveledName", "{0} +{1}"), DisplayName, FText::AsNumber(UpgradeLevel - 1)) : DisplayName;
}

FText AItemBase::WithShockLabel(const FText& Label) const
{
	return IsShorted() ? FText::Format(NSLOCTEXT("Item", "ShortedLabel", "{0} (먹통)"), DisplayName) : Label;
}

void AItemBase::PlayItemSound(USoundBase* Sound)
{
	if (HasAuthority() && Sound) MulticastPlayItemSound(Sound);
}

void AItemBase::MulticastPlayItemSound_Implementation(USoundBase* Sound)
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	// 들고 있으면 소유자 머리 위치에서, 바닥에 있으면 아이템 위치에서 들립니다.
	const FVector Location = Holder ? Holder->GetPawnViewLocation() : GetActorLocation();
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
}

void AItemBase::BeginPlay()
{
	Super::BeginPlay();
	// 강화 단계에 따른 수치를 처음 한 번 맞춥니다
	OnUpgradeChanged();
	// 블루프린트에서 붙인 부품(샷건 총열 등)까지 바닥 데칼 무늬를 받지 않게 합니다
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts) Part->SetReceivesDecals(false);
	ItemMesh->OnComponentBeginOverlap.AddDynamic(this, &AItemBase::OnFloorOverlap);
	// 맵에 놓인 아이템은 잠든 채로 시작해, 누가 차거나 부딪힐 때까지 놓인 자리 그대로 있습니다
	ItemMesh->OnComponentWake.AddDynamic(this, &AItemBase::OnFloorWake);
	if (HasAuthority()) ItemMesh->OnComponentHit.AddDynamic(this, &AItemBase::OnFloorHit);
	if (!Holder) StartFloorPhysics(false);
	// 자리를 잡은 뒤에는 네트워크에서도 잠들게 합니다
	if (!Holder) ScheduleFloorRest();
}

void AItemBase::StartFloorPhysics(bool bAwake)
{
	if (!HasAuthority() || !bSimulateOnFloor || Holder || !ItemMesh->GetStaticMesh() || !ItemMesh->GetBodySetup()) return;
	if (!FloorSurface)
	{
		// 탱탱볼처럼 튀지 않게, 바닥에 닿으면 거의 튀지 않고 금방 멈추게 합니다
		FloorSurface = NewObject<UPhysicalMaterial>(this);
		FloorSurface->Restitution = FloorBounciness;
		FloorSurface->Friction = FloorFriction;
		FloorSurface->bOverrideRestitutionCombineMode = true;
		FloorSurface->RestitutionCombineMode = EFrictionCombineMode::Min;
	}
	if (bRiding)
	{
		// 카트에 고정돼 있다가 꺼내진 물건의 충돌을 되돌립니다
		bRiding = false;
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	ItemMesh->SetPhysMaterialOverride(FloorSurface);
	ItemMesh->SetAngularDamping(FloorRollDamping);
	ItemMesh->SetLinearDamping(FloorSlideDamping);
	ItemMesh->SetMassOverrideInKg(NAME_None, GetItemMassKg(), true);
	// 떨어져 부딪히는 소리를 내려면 부딪힘을 알아야 합니다
	ItemMesh->SetNotifyRigidBodyCollision(true);
	// 서버만 시뮬레이션합니다. 클라이언트는 복제된 이동(물리 상태 포함)을 따라갑니다
	ItemMesh->SetSimulatePhysics(true);
	if (bAwake) ItemMesh->WakeRigidBody();
	else ItemMesh->PutRigidBodyToSleep();
}

void AItemBase::SetFloorPhysicsFrozen(bool bFrozen)
{
	if (!HasAuthority() || Holder) return;
	// 카트에 고정돼 있었으면 거기서 떼고, 이제 부른 쪽이 옮깁니다
	if (bRiding)
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		bRiding = false;
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (bFrozen)
	{
		// 리프트가 직접 옮기는 동안은 위치가 계속 바뀌므로 네트워크에서 깨워 둡니다
		GetWorldTimerManager().ClearTimer(FloorRestTimer);
		SetNetDormancy(DORM_Awake);
		ItemMesh->SetSimulatePhysics(false);
	}
	else
	{
		StartFloorPhysics(true);
		ScheduleFloorRest();
	}
	ForceNetUpdate();
}

void AItemBase::SetRidingOn(USceneComponent* Basket)
{
	if (!HasAuthority() || Holder || (Basket != nullptr) == bRiding) return;
	if (!Basket)
	{
		SetFloorPhysicsFrozen(false);
		return;
	}
	SetFloorPhysicsFrozen(true);
	// 겨누고 주울 수는 있지만, 카트와 서로 부딪혀 밀어내지는 않게 합니다
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AttachToComponent(Basket, FAttachmentTransformRules::KeepWorldTransform);
	bRiding = true;
}

void AItemBase::OnRep_AttachmentReplication()
{
	// 물리로 움직이던 몸체는 붙여도 따라가지 않으므로 먼저 멈춥니다. 떼어지면 복제된 이동이 물리를 다시 켭니다
	const bool bOnCart = Cast<AShoppingCartActor>(GetAttachmentReplication().AttachParent) != nullptr;
	if (bOnCart) ItemMesh->SetSimulatePhysics(false);
	if (bOnCart != bRiding)
	{
		bRiding = bOnCart;
		ItemMesh->SetCollisionEnabled(bOnCart ? ECollisionEnabled::QueryOnly : ECollisionEnabled::QueryAndPhysics);
	}
	Super::OnRep_AttachmentReplication();
}

void AItemBase::OnFloorOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 캐릭터·괴물의 몸통(캡슐)이 걸어 들어오면, 걷는 방향으로 살짝 튀어 오르며 밀려납니다
	const APawn* Walker = Cast<APawn>(OtherActor);
	if (!HasAuthority() || Holder || GrabbedBy.IsValid() || !Walker || OtherComp != Walker->GetRootComponent() || !ItemMesh->IsSimulatingPhysics()) return;
	const FVector WalkVelocity = Walker->GetVelocity() * FVector(1.0f, 1.0f, 0.0f);
	if (WalkVelocity.Size() < KickMinWalkSpeed) return;
	// 시작 리프트에 팔려고 올려 둔 물건은 발에 차여 밖으로 나가지 않습니다
	if (AStartLiftActor::IsOverDeck(GetWorld(), GetActorLocation())) return;
	// 무거울수록 발에 덜 밀립니다. KickFullSpeedMassKg까지는 그대로, 그보다 무거우면 무게에 반비례해 줄어듭니다
	const float Share = FMath::Clamp(KickFullSpeedMassKg / FMath::Max(GetItemMassKg(), 0.01f), 0.12f, 1.0f);
	ItemMesh->AddImpulse((WalkVelocity * KickSpeedScale + FVector(0.0f, 0.0f, KickLift)) * Share, NAME_None, true);
}

void AItemBase::MuteLanding(float Seconds)
{
	NextLandingTime = FMath::Max(NextLandingTime, GetWorld()->GetTimeSeconds() + Seconds);
}

void AItemBase::OnFloorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// 손에 잡혀 끌리는 동안은 끄는 소리가 따로 나므로 부딪히는 소리는 내지 않습니다
	const double Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || Holder || GrabbedBy.IsValid() || Now < NextLandingTime) return;
	// 충격량을 무게로 나누면 부딪히면서 바뀐 빠르기입니다. 구르거나 자리를 잡는 정도는 조용히 넘어갑니다
	const float HitSpeed = NormalImpulse.Size() / FMath::Max(GetItemMassKg(), 0.01f);
	if (HitSpeed < LandingMinSpeed) return;
	NextLandingTime = Now + 0.25;
	UE_LOG(LogDimhallow, Verbose, TEXT("[Sound][Server] %s lands at %.0f cm/s"), *GetName(), HitSpeed);
	MulticastPlayLanding(FMath::GetMappedRangeValueClamped(FVector2f(LandingMinSpeed, FMath::Max(LandingFullSpeed, LandingMinSpeed + 1.0f)), FVector2f(0.3f, 1.0f), HitSpeed));
}

void AItemBase::MulticastPlayLanding_Implementation(float Volume)
{
	USoundBase* Sound = LandingSound ? LandingSound.Get() : GetItemMassKg() >= LandingHeavyMassKg ? LandingHeavySound.Get() : LandingLightSound.Get();
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation(), FRotator::ZeroRotator, Volume, FMath::FRandRange(0.94f, 1.06f), 0.f, Attenuation);
}

float AItemBase::GetItemMassKg() const
{
	if (ItemMassKg > 0.0f) return ItemMassKg;
	// 따로 정하지 않았으면 크기로 어림합니다: 1리터에 2kg, 0.3~10kg
	const UStaticMesh* Mesh = ItemMesh->GetStaticMesh();
	if (!Mesh) return 1.0f;
	const FVector Size = Mesh->GetBounds().BoxExtent * 2.0f * GetActorScale3D().GetAbs();
	return FMath::Clamp(Size.X * Size.Y * Size.Z * 0.002f, 0.3f, 10.0f);
}

bool AItemBase::CanBeGrabbed() const
{
	return !Holder && !IsActorBeingDestroyed() && ItemMesh->IsSimulatingPhysics();
}

void AItemBase::ScheduleFloorRest()
{
	if (!HasAuthority()) return;
	GetWorldTimerManager().SetTimer(FloorRestTimer, this, &AItemBase::RestOnFloor, FMath::Max(FloorRestDelay, 0.1f), false);
}

void AItemBase::RestOnFloor()
{
	if (!HasAuthority() || Holder) return;
	// 바닥에서 켜진 조명탄처럼 스스로 상태가 바뀌는 동안, 손에 끌려가거나 아직 구르는 동안은 깨어 있다가 나중에 다시 봅니다
	if (IsBusyOnFloor() || GrabbedBy.IsValid() || (ItemMesh->IsSimulatingPhysics() && ItemMesh->RigidBodyIsAwake()))
	{
		ScheduleFloorRest();
		return;
	}
	// 바닥에 가만히 놓인 아이템은 서버가 매 네트워크 갱신마다 바뀐 것이 있는지 비교하지 않게 합니다.
	// 바뀔 때는 ForceNetUpdate가 한 번 보내고, 주우거나 물리로 깨어나면 다시 깨어납니다
	SetNetDormancy(DORM_DormantAll);
}

void AItemBase::OnFloorWake(UPrimitiveComponent* WakingComponent, FName BoneName)
{
	// 잠든 아이템을 차거나 무언가 부딪혀 깨어나면, 다시 멈출 때까지 움직임을 보내야 하므로 휴면을 풀었다가 나중에 다시 재웁니다
	if (!HasAuthority() || Holder) return;
	SetNetDormancy(DORM_Awake);
	ScheduleFloorRest();
}

void AItemBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AItemBase, Holder);
	DOREPLIFETIME(AItemBase, bEquipped);
	DOREPLIFETIME(AItemBase, Shock);
	DOREPLIFETIME(AItemBase, UpgradeLevel);
	DOREPLIFETIME(AItemBase, StackCount);
}

FText AItemBase::GetInteractionText_Implementation() const
{
	return StackCount > 1 ? FText::Format(NSLOCTEXT("Item", "PickupStack", "{0} ({1}개)"), InteractionText, FText::AsNumber(StackCount)) : InteractionText;
}

FText AItemBase::GetSlotLabel() const
{
	return WithShockLabel(WithStackLabel(GetLeveledName()));
}

void AItemBase::OnPickedUp(APawn* NewHolder)
{
	if (!HasAuthority() || !NewHolder) return;

	// 소유자를 플레이어로 바꿔야 이 액터를 통해 사용 요청 RPC를 보낼 수 있습니다.
	GetWorldTimerManager().ClearTimer(FloorRestTimer);
	SetNetDormancy(DORM_Awake);
	Holder = NewHolder;
	bEquipped = false;
	SetOwner(NewHolder);
	ApplyHeldState();
	ForceNetUpdate();
	PlayItemSound(PickupSound);
}

void AItemBase::OnDropped(const FVector& Location, const FRotator& Rotation)
{
	if (!HasAuthority()) return;

	SetEquipped(false);
	GrabbedBy = nullptr;
	Holder = nullptr;
	SetOwner(nullptr);
	ApplyHeldState();
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	// 놓인 자리에서 물리로 떨어져 바닥에 자리 잡습니다
	StartFloorPhysics(true);
	// 지직거릴 때 손에서 놓으면 먹통이 되지 않습니다
	if (IsAboutToShort())
	{
		GetWorldTimerManager().ClearTimer(ShockTimer);
		SetShock(EItemShock::None);
	}
	ForceNetUpdate();
	ScheduleFloorRest();
}

void AItemBase::SetEquipped(bool bNewEquipped)
{
	if (!HasAuthority() || bEquipped == bNewEquipped) return;

	// 손에서 내려가면 누르고 있던 사용도 끝냅니다. 예: 오르골 재생 중지
	if (!bNewEquipped) StopUse();
	bEquipped = bNewEquipped;
	ApplyHeldState();
	ForceNetUpdate();
}

void AItemBase::OnRep_HeldState()
{
	ApplyHeldState();
}

void AItemBase::ApplyHeldState()
{
	const bool bHeld = Holder != nullptr;

	// 손에 든 모습은 캐릭터의 장착 메시가 그립니다. 이 액터의 메시는 바닥에 있을 때만 보입니다.
	ItemMesh->SetVisibility(!bHeld, false);
	// 들고 있는 동안은 블루프린트에서 추가한 충돌체까지 모두 꺼서 시선 검사와 줍기 대상에서 빠지게 합니다.
	SetActorEnableCollision(!bHeld);

	if (bHeld)
	{
		// 물리로 움직이는 몸체는 붙일 수 없으므로 먼저 멈춥니다
		ItemMesh->SetSimulatePhysics(false);
		// 서버의 빛·소리 판정이 소유자 시선을 따르도록 모든 컴퓨터에서 카메라에 붙입니다.
		USceneComponent* AttachParent = Holder->FindComponentByClass<UCameraComponent>();
		if (!AttachParent) AttachParent = Holder->GetRootComponent();
		// 버린 뒤에도 원래 크기로 보이도록 바닥에서의 크기를 유지합니다.
		FTransform Offset = HeldOffset;
		Offset.SetScale3D(GetActorScale3D());
		AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		SetActorRelativeTransform(Offset);
	}
	else if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
}

bool AItemBase::CanHolderRequest() const
{
	return Holder && Holder->IsLocallyControlled() && bEquipped;
}

bool AItemBase::CanHolderUse() const
{
	if (!HasAuthority() || !Holder || !bEquipped || Holder->IsActorBeingDestroyed()) return false;

	// 탈출했거나 나가는 중인 플레이어는 인벤토리가 잠겨 있습니다.
	const UInventoryComponent* Inventory = Holder->FindComponentByClass<UInventoryComponent>();
	// 기절하면 잠기지만, 스스로에게 쓰는 구급상자는 쓸 수 있습니다
	const ADimhallowCharacter* Down = CanUseWhileDowned() ? Cast<ADimhallowCharacter>(Holder) : nullptr;
	if (!Inventory || (Inventory->IsLocked() && !(Down && Down->CanReviveSelf()))) return false;

	// 메뉴가 열려 시점 입력이 차단된 동안은 사용하지 않습니다.
	const APlayerController* PC = Cast<APlayerController>(Holder->GetController());
	return PC && PC->GetPawn() == Holder && !PC->IsLookInputIgnored();
}

void AItemBase::RequestStartUse()
{
	if (CanHolderRequest()) ServerStartUse();
}

void AItemBase::RequestStopUse()
{
	if (CanHolderRequest()) ServerStopUse();
}

void AItemBase::RequestReload()
{
	if (CanHolderRequest()) ServerReload();
}

void AItemBase::ServerStartUse_Implementation()
{
	if (!CanHolderUse()) return;
	if (IsShorted())
	{
		PlayItemSound(ShortedUseSound);
		return;
	}
	StartUse();
}

void AItemBase::ServerStopUse_Implementation()
{
	// 손을 떼는 요청은 메뉴가 열려 있어도 받아서 계속 재생되는 일이 없게 합니다.
	if (HasAuthority() && bEquipped) StopUse();
}

void AItemBase::CancelUseOnServer()
{
	if (HasAuthority() && bEquipped) StopUse();
}

void AItemBase::ServerReload_Implementation()
{
	if (CanHolderUse() && !IsShorted()) Reload();
}
