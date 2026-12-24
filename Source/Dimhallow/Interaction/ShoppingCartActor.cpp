// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/ShoppingCartActor.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

AShoppingCartActor::AShoppingCartActor()
{
	// 굴러가는 소리를 각자 컴퓨터에서 맞춥니다
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	CartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CartMesh"));
	SetRootComponent(CartMesh);
	CartMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Items/ShoppingCart/SM_ShoppingCart.SM_ShoppingCart")));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/ShoppingCart/SM_ShoppingCart.SM_ShoppingCart"));
	if (Mesh.Succeeded()) CartMesh->SetStaticMesh(Mesh.Object);

	// 아이템과 같은 물리 물체지만, 사람은 통과하지 못하고 부딪힙니다(밀면 조금 밀립니다)
	// 물체 종류가 PhysicsBody라 WorldStatic만 찾는 바닥·벽 검사에는 걸리지 않습니다
	CartMesh->SetMobility(EComponentMobility::Movable);
	CartMesh->SetCollisionObjectType(ECC_PhysicsBody);
	CartMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CartMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	CartMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CartMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	CartMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CartMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CartMesh->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	CartMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	CartMesh->SetCanEverAffectNavigation(false);
	CartMesh->BodyInstance.bUseCCD = true;
	// 넘어지지 않게 앞뒤·좌우로는 기울지 않고, 바닥 위에서 미끄러지고 도는 것만 합니다
	CartMesh->BodyInstance.bLockXRotation = true;
	CartMesh->BodyInstance.bLockYRotation = true;
	CartMesh->BodyInstance.DOFMode = EDOFMode::SixDOF;

	static ConstructorHelpers::FObjectFinder<USoundBase> Roll(TEXT("/Game/Audio/Interaction/Cart_RollLoop.Cart_RollLoop"));
	if (Roll.Succeeded()) RollSound = Roll.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Bump(TEXT("/Game/Audio/Interaction/Cart_Bump.Cart_Bump"));
	if (Bump.Succeeded()) BumpSound = Bump.Object;
}

void AShoppingCartActor::BeginPlay()
{
	Super::BeginPlay();
	// 메시를 가져오기 전에 켠 에디터에서는 기본값에 메시가 비어 있으므로, 여기서 한 번 더 불러옵니다
	if (!CartMesh->GetStaticMesh())
		if (UStaticMesh* Loaded = CartMeshAsset.LoadSynchronous()) CartMesh->SetStaticMesh(Loaded);
	// 사람이 건드리거나 밀기 전까지는 잠들어 있다가, 부딪히면 깨어나 굴러갑니다
	if (HasAuthority()) CartMesh->OnComponentHit.AddDynamic(this, &AShoppingCartActor::OnCartHit);
	StartPhysics(false);
}

void AShoppingCartActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFrozen) RollingSound.Stop();
	else RollingSound.Update(CartMesh, RollSound, DeltaSeconds, PushMoveSpeed, SoundRadius);
}

void AShoppingCartActor::OnCartHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// 바닥에 닿는 것과 사람에게 닿는 것은 빼고, 벽이나 물건에 부딪힐 때만 덜컹거립니다
	if (!HasAuthority() || Cast<APawn>(OtherActor) || FMath::Abs(NormalImpulse.GetSafeNormal().Z) > 0.7f) return;
	const float HitSpeed = NormalImpulse.Size() / FMath::Max(CartMassKg, 1.0f);
	if (HitSpeed < BumpMinSpeed) return;
	// 벽에 대고 계속 미는 동안은 한 번만 납니다
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bNewBump = Now - LastBumpTime > 0.5;
	LastBumpTime = Now;
	if (bNewBump) UE_LOG(LogDimhallow, Verbose, TEXT("[Sound][Server] %s bumps at %.0f cm/s"), *GetName(), HitSpeed);
	if (bNewBump) MulticastPlayBump(FMath::Clamp(HitSpeed / 350.0f, 0.35f, 1.0f));
}

void AShoppingCartActor::MulticastPlayBump_Implementation(float Volume)
{
	if (!BumpSound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, BumpSound, GetActorLocation(), FRotator::ZeroRotator, Volume, FMath::FRandRange(0.95f, 1.05f), 0.0f, Attenuation);
}

void AShoppingCartActor::StartPhysics(bool bAwake)
{
	if (!HasAuthority() || !CartMesh->GetStaticMesh() || !CartMesh->GetBodySetup()) return;
	if (!FloorSurface)
	{
		FloorSurface = NewObject<UPhysicalMaterial>(this);
		FloorSurface->Friction = FloorFriction;
		FloorSurface->Restitution = 0.05f;
		FloorSurface->bOverrideRestitutionCombineMode = true;
		FloorSurface->RestitutionCombineMode = EFrictionCombineMode::Min;
	}
	CartMesh->SetPhysMaterialOverride(FloorSurface);
	CartMesh->SetLinearDamping(RollDamping);
	CartMesh->SetAngularDamping(SpinDamping);
	CartMesh->SetMassOverrideInKg(NAME_None, CartMassKg, true);
	// 무게중심을 바퀴 쪽으로 내려서, 물건이 한쪽에 쏠려도 덜 흔들립니다
	CartMesh->SetCenterOfMass(FVector(0.0f, 0.0f, -25.0f));
	// 서버만 시뮬레이션합니다. 클라이언트는 복제된 이동을 따라갑니다
	CartMesh->SetNotifyRigidBodyCollision(true);
	CartMesh->SetSimulatePhysics(true);
	if (bAwake) CartMesh->WakeRigidBody();
	else CartMesh->PutRigidBodyToSleep();
}

void AShoppingCartActor::SetPhysicsFrozen(bool bInFrozen)
{
	if (!HasAuthority()) return;
	bFrozen = bInFrozen;
	if (bFrozen)
	{
		StopPush();
		CartMesh->SetSimulatePhysics(false);
	}
	else StartPhysics(true);
	ForceNetUpdate();
}

bool AShoppingCartActor::CanBePushed() const
{
	return !bFrozen && !PushedBy;
}

FVector AShoppingCartActor::GetPushTarget(const ADimhallowCharacter* Player) const
{
	const FRotator Facing(0.0f, Player->GetViewRotation().Yaw, 0.0f);
	const FVector Feet = Player->GetActorLocation();
	return FVector(Feet.X, Feet.Y, GetActorLocation().Z) + Facing.Vector() * PushHoldDistance;
}

bool AShoppingCartActor::StartPush(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player) || !CanBePushed() || !CartMesh->IsSimulatingPhysics()) return false;
	// 손이 손잡이에 닿아야 잡습니다. 카트 어디를 겨눴든 손잡이까지 거리로 봅니다
	const FVector Handle = CartMesh->GetComponentTransform().TransformPosition(FVector(-54.0f, 0.0f, 100.0f));
	if (FVector::Dist(Player->GetPawnViewLocation(), Handle) > PushReach) return false;
	PushedBy = Player;
	CartMesh->WakeRigidBody();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Cart][Server] %s pushes %s"), *GetNameSafe(Player), *GetName());
	return true;
}

void AShoppingCartActor::StopPush()
{
	if (!HasAuthority() || !PushedBy) return;
	UE_LOG(LogDimhallow, Log, TEXT("[Cart][Server] %s lets go of %s"), *GetNameSafe(PushedBy), *GetName());
	PushedBy = nullptr;
	ForceNetUpdate();
}

bool AShoppingCartActor::UpdatePush(float DeltaSeconds)
{
	ADimhallowCharacter* Player = PushedBy;
	if (!HasAuthority() || !IsValid(Player) || bFrozen || !CartMesh->IsSimulatingPhysics())
	{
		StopPush();
		return false;
	}
	// 미는 사람 앞의 자리로 끌려갑니다. 벽에 걸려 사람과 너무 멀어지면 손을 놓습니다.
	// 자리까지가 아니라 사람과의 거리로 보므로, 시선을 휙 돌려 자리가 반대편으로 가도 놓치지 않고 돌아 따라옵니다
	if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) > PushHoldDistance + PushBreakDistance)
	{
		StopPush();
		return false;
	}
	const FVector Target = GetPushTarget(Player);
	FVector Lag = Target - GetActorLocation();
	Lag.Z = 0.0f;
	// 미는 사람의 걸음 빠르기를 그대로 따라가고, 남은 거리만큼 더 당겨집니다. 위아래 속도(경사, 낙하)는 물리에 맡깁니다
	FVector Velocity = Player->GetVelocity() * FVector(1.0f, 1.0f, 0.0f) + Lag * PushFollowGain;
	Velocity = Velocity.GetClampedToMaxSize(MaxPushSpeed);
	Velocity.Z = CartMesh->GetPhysicsLinearVelocity().Z;
	CartMesh->SetPhysicsLinearVelocity(Velocity);
	// 바라보는 방향으로 손잡이를 돌립니다
	const float TurnLeft = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Player->GetViewRotation().Yaw);
	const float TurnRate = FMath::Clamp(TurnLeft * PushTurnGain, -MaxPushTurnRate, MaxPushTurnRate);
	CartMesh->SetPhysicsAngularVelocityInDegrees(FVector(0.0f, 0.0f, TurnRate));
	CartMesh->WakeRigidBody();
	return true;
}

FText AShoppingCartActor::GetInteractionText_Implementation() const
{
	// 카트에는 안내 문구를 띄우지 않습니다
	return FText::GetEmpty();
}

void AShoppingCartActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShoppingCartActor, PushedBy);
	DOREPLIFETIME(AShoppingCartActor, bFrozen);
}
