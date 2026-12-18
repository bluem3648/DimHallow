// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/WellWinchActor.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/WellGhost.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWellWinchActor::AWellWinchActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(20.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PulleyMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_Pulley.SM_Well_Pulley"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrankMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_Crank.SM_Well_Crank"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RopeMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_RopeSegment.SM_Well_RopeSegment"));

	Pulley = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pulley"));
	Pulley->SetupAttachment(Root);
	Pulley->SetRelativeLocation(FVector(0.0f, 0.0f, 320.0f));
	Pulley->SetStaticMesh(PulleyMesh.Object);
	Pulley->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pulley->SetCanEverAffectNavigation(false);

	// 드럼은 오른쪽 기둥(y +110) 앞면에서 바깥(+X)으로 튀어나와 손 높이에 있습니다.
	Crank = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crank"));
	Crank->SetupAttachment(Root);
	// 기둥 바깥쪽 모서리에서 비스듬히 뻗어 나와 기둥 버팀목과 겹치지 않습니다
	Crank->SetRelativeLocation(FVector(8.0f, 116.0f, 110.0f));
	Crank->SetRelativeRotation(FRotator(0.0f, CrankYaw, 0.0f));
	Crank->SetStaticMesh(CrankMesh.Object);
	Crank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crank->SetCanEverAffectNavigation(false);

	Rope = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rope"));
	Rope->SetupAttachment(Root);
	Rope->SetStaticMesh(RopeMesh.Object);
	Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetCanEverAffectNavigation(false);
	Rope->SetCastShadow(false);

	// 시선 검사(Visibility)만 막는 상자라 사람과 괴물은 그대로 지나갑니다.
	CrankZone = CreateDefaultSubobject<UBoxComponent>(TEXT("CrankZone"));
	CrankZone->SetupAttachment(Crank);
	CrankZone->SetRelativeLocation(FVector(30.0f, 0.0f, -4.0f));
	CrankZone->SetBoxExtent(FVector(28.0f, 16.0f, 26.0f));
	CrankZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CrankZone->SetCollisionObjectType(ECC_WorldDynamic);
	CrankZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	CrankZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CrankZone->SetCanEverAffectNavigation(false);
	CrankZone->SetHiddenInGame(true);

	// 보물 상자: 뚜껑 고리에 줄이 묶여 매달립니다. 원점은 상자 바닥 가운데입니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrateMesh(TEXT("/Game/MapGen/Modules/Well/Crate/SM_WellCrate_Body.SM_WellCrate_Body"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LidMesh(TEXT("/Game/MapGen/Modules/Well/Crate/SM_WellCrate_Lid.SM_WellCrate_Lid"));
	Crate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crate"));
	Crate->SetupAttachment(Root);
	Crate->SetStaticMesh(CrateMesh.Object);
	Crate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crate->SetCanEverAffectNavigation(false);

	CrateLid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateLid"));
	CrateLid->SetupAttachment(Crate);
	CrateLid->SetRelativeLocation(CrateLidHinge);
	CrateLid->SetStaticMesh(LidMesh.Object);
	CrateLid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrateLid->SetCanEverAffectNavigation(false);

	// 괴물 빛 감지(LightSourceComponent)에 등록하지 않는 그냥 조명이라 괴물은 못 봅니다.
	// 그림자를 드리우므로 뚜껑이 닫힌 동안은 판자 틈으로만 새어 나옵니다
	CrateGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("CrateGlow"));
	CrateGlow->SetupAttachment(Crate);
	CrateGlow->SetRelativeLocation(FVector(0.0f, 0.0f, 14.0f));
	CrateGlow->SetIntensityUnits(ELightUnits::Candelas);
	CrateGlow->SetIntensity(CrateGlowIntensity);
	CrateGlow->SetAttenuationRadius(CrateGlowRadius);
	CrateGlow->SetSourceRadius(2.0f);
	CrateGlow->SetLightColor(FLinearColor(1.0f, 0.72f, 0.4f));
	CrateGlow->SetCastShadows(true);

	// 상자에서 나온 빛이 우물을 타고 올라와 입구로 새어 나옵니다. 상자 깊이에 맞춰 UpdateMouthGlow가 조절합니다.
	// 좁게 위로만 비추므로 그림자는 쓰지 않습니다
	MouthBeam = CreateDefaultSubobject<USpotLightComponent>(TEXT("MouthBeam"));
	MouthBeam->SetupAttachment(Root);
	MouthBeam->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	MouthBeam->SetIntensityUnits(ELightUnits::Candelas);
	MouthBeam->SetLightColor(FLinearColor(1.0f, 0.72f, 0.4f));
	MouthBeam->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RaysMesh(TEXT("/Game/MapGen/Modules/Well/Glow/SM_Well_GlowShaft.SM_Well_GlowShaft"));
	MouthRays = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MouthRays"));
	MouthRays->SetupAttachment(Root);
	MouthRays->SetStaticMesh(RaysMesh.Object);
	MouthRays->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MouthRays->SetCanEverAffectNavigation(false);
	MouthRays->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Creak(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
	CreakSound = Creak.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Wood(TEXT("/Game/Audio/Monster/WellGhost/WG_WoodCreak.WG_WoodCreak"));
	CreakWoodSound = Wood.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> RopeRun(TEXT("/Game/Audio/Monster/WellGhost/WG_RopeRun.WG_RopeRun"));
	RopeRunSound = RopeRun.Object;
	LidOpenSound = Creak.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Thud(TEXT("/Game/Audio/Items/Battery_Drop.Battery_Drop"));
	CrateLandSound = Thud.Object;

	// Coin 블루프린트는 청동 동전, Totem 블루프린트는 비취 조각입니다
	static ConstructorHelpers::FClassFinder<AItemBase> Coin(TEXT("/Game/Items/BP_Item_Valuable_Coin"));
	static ConstructorHelpers::FClassFinder<AItemBase> Jade(TEXT("/Game/Items/BP_Item_Valuable_Totem"));
	if (Coin.Class) CrateLootPool.Add(Coin.Class);
	if (Jade.Class) CrateLootPool.Add(Jade.Class);
}

void AWellWinchActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLength(MaxRopeLength);
}

void AWellWinchActor::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) RopeLength = MaxRopeLength;
	DrawnLength = -1.0f;
	CrateLid->SetRelativeLocation(CrateLidHinge);
	CrateGlow->SetAttenuationRadius(CrateGlowRadius);
	CrateInsideMaterial = Crate->CreateDynamicMaterialInstance(1);
	MouthRaysMaterial = MouthRays->CreateDynamicMaterialInstance(0);
	SetCrateGlow(0.0f);
	NextSway = FMath::FRandRange(SwayInterval.X, SwayInterval.Y);
	OnRep_CrateState();
}

void AWellWinchActor::OnRep_CrateState()
{
	Crate->SetVisibility(CrateState != EWellCrateState::Lost, true);
	// 땅에 놓인 상자는 사람만 막고, 시선 검사는 통과시켜 안에 든 보물을 바로 주울 수 있게 합니다
	const bool bOnGround = CrateState == EWellCrateState::Dropped;
	for (UStaticMeshComponent* Part : { Crate.Get(), CrateLid.Get() })
	{
		Part->SetCollisionEnabled(bOnGround ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		if (bOnGround) Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

void AWellWinchActor::SetCrateGlow(float OpenAmount)
{
	CrateGlow->SetIntensity(FMath::Lerp(CrateGlowIntensity, CrateOpenGlowIntensity, OpenAmount));
	if (CrateInsideMaterial) CrateInsideMaterial->SetScalarParameterValue(TEXT("Glow"), FMath::Lerp(CrateInsideGlow, CrateOpenInsideGlow, OpenAmount));
}

void AWellWinchActor::UpdateMouthGlow(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 보물이 우물 안에 매달려 있는 동안만 켜집니다. 귀신이 나오며 상자를 놓치거나 상자가 밖으로 나오면 꺼집니다
	const float Target = CrateState == EWellCrateState::Hanging ? 1.0f : 0.0f;
	MouthGlowAlpha = FMath::FInterpConstantTo(MouthGlowAlpha, Target, DeltaSeconds, 1.0f / FMath::Max(MouthGlowFadeTime, 0.05f));
	const bool bLit = MouthGlowAlpha > 0.0f;
	if (MouthBeam->IsVisible() != bLit) MouthBeam->SetVisibility(bLit);
	if (MouthRays->IsVisible() != bLit) MouthRays->SetVisibility(bLit);
	if (!bLit) return;

	// 상자가 올라올수록 빛줄기가 밝아집니다. 지붕에 닿는 밝기는 깊이와 상관없이 같도록 거리의 제곱을 곱합니다
	const float Raised = FMath::Clamp(FMath::GetRangePct(MaxRopeLength, MinRopeLength, FMath::Max(DrawnLength, MinRopeLength)), 0.0f, 1.0f);
	if (MouthRaysMaterial)
		MouthRaysMaterial->SetScalarParameterValue(TEXT("Strength"), FMath::Lerp(MouthRayStrength, MouthRayNearStrength, Raised) * MouthGlowAlpha);

	if (CrateState != EWellCrateState::Hanging)
	{
		// 꺼지는 동안에는 마지막 자리에서 어두워지기만 합니다
		MouthBeam->SetIntensity(MouthBeamCandela * MouthGlowAlpha);
		return;
	}
	const float Bottom = FMath::Min(HangingRopeTop.Z - FMath::Max(DrawnLength, MinRopeLength), MouthHeight - 60.0f);
	const float Depth = MouthHeight - Bottom;
	MouthBeamCandela = MouthBeamBrightness * FMath::Square((Depth + 180.0f) / 100.0f);
	MouthBeam->SetRelativeLocation(FVector(0.0f, 0.0f, Bottom));
	const float Cone = FMath::RadiansToDegrees(FMath::Atan(MouthBeamRadius / Depth));
	MouthBeam->SetOuterConeAngle(Cone);
	MouthBeam->SetInnerConeAngle(Cone * 0.3f);
	MouthBeam->SetAttenuationRadius((Depth + 250.0f) * 1.5f);
	MouthBeam->SetIntensity(MouthBeamCandela * MouthGlowAlpha);
}

FTransform AWellWinchActor::GetHangingCrateTransform(float Length, const FQuat& Tilt) const
{
	// 줄 끝(뚜껑 고리 위 매듭)에서 상자 원점(바닥)까지 매듭 높이만큼 내려갑니다
	return FTransform(Tilt, HangingRopeTop + Tilt.RotateVector(FVector(0.0f, 0.0f, -Length - CrateKnotHeight)));
}

void AWellWinchActor::ReleaseForGhostOnServer()
{
	if (!HasAuthority() || bLocked) return;
	bLocked = true;
	Cranker = nullptr;
	LoseCrateOnServer();
	ForceNetUpdate();
	if (RopeLength < MaxRopeLength - 1.0f) MulticastRopeRun();
}

void AWellWinchActor::MulticastRopeRun_Implementation()
{
	if (!RopeRunSound || GetNetMode() == NM_DedicatedServer) return;
	// 손잡이가 거꾸로 휙휙 돌며 줄이 촤르륵 풀립니다
	RopeRunAudio = UGameplayStatics::SpawnSoundAtLocation(this, RopeRunSound, CrankZone->GetComponentLocation());
	RopeRunStart = GetWorld()->GetTimeSeconds();
}

void AWellWinchActor::BeginHangOnServer(float Length)
{
	if (!HasAuthority()) return;
	bLocked = false;
	RopeLength = FMath::Clamp(Length, MinRopeLength, MaxRopeLength);
	ForceNetUpdate();
}

void AWellWinchActor::SetLeashGhostOnServer(AWellGhost* Ghost)
{
	if (!HasAuthority()) return;
	LeashGhost = Ghost;
	ForceNetUpdate();
}

void AWellWinchActor::LoseCrateOnServer()
{
	if (!HasAuthority() || CrateState != EWellCrateState::Hanging) return;
	CrateState = EWellCrateState::Lost;
	OnRep_CrateState();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Well] %s lost its crate down the well"), *GetName());
}

void AWellWinchActor::DropCrateOnServer()
{
	if (!HasAuthority() || CrateState != EWellCrateState::Hanging) return;

	// 우물 밖 정해진 자리 아래에서 땅을 찾습니다. 사람·아이템·이 액터는 무시합니다
	const FTransform& Well = GetActorTransform();
	FVector Land = Well.TransformPosition(CrateLandSpot);
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(WellCrateLand), false, this);
	FCollisionObjectQueryParams Statics;
	Statics.AddObjectTypesToQuery(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Land + FVector(0.0f, 0.0f, 200.0f), Land - FVector(0.0f, 0.0f, 400.0f), Statics, Query))
		Land = Ground.ImpactPoint;

	CrateLandLocation = Land;
	CrateLandYaw = GetActorRotation().Yaw + FMath::FRandRange(-CrateLandYawSpread, CrateLandYawSpread);
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	CrateDropTime = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	CrateState = EWellCrateState::Dropped;
	OnRep_CrateState();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Well] %s crate is up and drops at %s"), *GetName(), *Land.ToCompactString());
}

void AWellWinchActor::SpawnCrateLoot()
{
	bCrateLootSpawned = true;
	if (CrateLootPool.Num() == 0 || CrateLootSpots.Num() == 0) return;

	// 땅에 놓인 상자 바닥에, 동전·비취 중 무작위로 하나씩 정해진 자리에 놓습니다. 아이템은 물리가 없어 그 자리에 그대로 있습니다
	const FTransform CrateWorld(FRotator(0.0f, CrateLandYaw, 0.0f), CrateLandLocation);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	int32 Count = 0;
	for (int32 Index = 0; Index < CrateLootCount; ++Index)
	{
		const TSubclassOf<AItemBase> ItemClass = CrateLootPool[FMath::RandRange(0, CrateLootPool.Num() - 1)];
		if (!ItemClass) continue;
		const FVector Floor = CrateWorld.TransformPosition(CrateLootSpots[Index % CrateLootSpots.Num()]);
		const FRotator Facing(0.0f, CrateLandYaw + FMath::FRandRange(-40.0f, 40.0f), 0.0f);
		AItemBase* Item = GetWorld()->SpawnActor<AItemBase>(ItemClass, FTransform(Facing, Floor), Params);
		if (!Item) continue;
		// 메시 밑면이 상자 바닥에 닿게 올립니다. 메시가 루트이면 상대 위치가 곧 월드 위치라, 액터 기준 변환으로 다시 구합니다
		if (const UStaticMeshComponent* Mesh = Item->GetItemMesh(); Mesh && Mesh->GetStaticMesh())
		{
			const FTransform MeshInActor = Mesh->GetComponentTransform().GetRelativeTransform(Item->GetActorTransform());
			const FBox Box = Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(MeshInActor * FTransform(Facing));
			Item->SetActorLocation(Floor + FVector(0.0f, 0.0f, -Box.Min.Z));
		}
		++Count;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Well] %s crate holds %d items"), *GetName(), Count);
}

void AWellWinchActor::TickCrateDrop()
{
	if (CrateState != EWellCrateState::Dropped || bCrateSettled) return;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const float Since = static_cast<float>((GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds()) - CrateDropTime);

	const FTransform& Well = GetActorTransform();
	const FTransform Start = GetHangingCrateTransform(MinRopeLength, FQuat::Identity) * Well;
	const FQuat EndRotation = FRotator(0.0f, CrateLandYaw, 0.0f).Quaternion();
	const float LandTime = CrateFlyTime + CrateBounceTime;

	FVector Location;
	FQuat Rotation;
	if (Since < CrateFlyTime)
	{
		// 줄에서 풀린 상자가 포물선을 그리며 우물 밖으로 날아가고, 가는 동안 한쪽으로 기울었다 바로 섭니다
		const float Alpha = FMath::Max(Since, 0.0f) / CrateFlyTime;
		Location = FMath::Lerp(Start.GetLocation(), FVector(CrateLandLocation), Alpha) + FVector(0.0f, 0.0f, CrateFlyArc * 4.0f * Alpha * (1.0f - Alpha));
		const FVector Travel = (FVector(CrateLandLocation) - Start.GetLocation()).GetSafeNormal2D();
		const FVector TipAxis = FVector::CrossProduct(FVector::UpVector, Travel).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FQuat Tip(TipAxis, FMath::DegreesToRadians(CrateTumbleAngle) * FMath::Sin(Alpha * PI));
		Rotation = Tip * FQuat::Slerp(Start.GetRotation(), EndRotation, Alpha);
	}
	else if (Since < LandTime)
	{
		// 땅에 닿아 작게 한 번 튀고, 앞쪽이 살짝 들렸다 내려앉습니다
		const float Alpha = (Since - CrateFlyTime) / CrateBounceTime;
		const float Hop = FMath::Sin(Alpha * PI);
		Location = FVector(CrateLandLocation) + FVector(0.0f, 0.0f, CrateBounceHeight * Hop);
		Rotation = EndRotation * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-6.0f * Hop));
	}
	else
	{
		Location = CrateLandLocation;
		Rotation = EndRotation;
	}
	Crate->SetWorldLocationAndRotation(Location, Rotation);

	if (Since >= CrateFlyTime && !bCrateLandHeard)
	{
		bCrateLandHeard = true;
		// 오래 지나서 들어온 사람에게는 소리를 들려주지 않습니다
		if (CrateLandSound && Since < LandTime + 1.0f && GetNetMode() != NM_DedicatedServer)
			UGameplayStatics::PlaySoundAtLocation(this, CrateLandSound, CrateLandLocation);
	}
	if (HasAuthority() && !bCrateLootSpawned && Since >= LandTime) SpawnCrateLoot();

	// 뚜껑: 끝에 살짝 더 젖혔다가 돌아오며 열립니다. 열리는 만큼 안쪽 빛이 밝아집니다
	const float LidStart = LandTime + LidOpenDelay;
	const float LidAlpha = FMath::Clamp((Since - LidStart) / LidOpenTime, 0.0f, 1.0f);
	const float C1 = 1.4f, C3 = C1 + 1.0f;
	const float Eased = LidAlpha <= 0.0f ? 0.0f : 1.0f + C3 * FMath::Pow(LidAlpha - 1.0f, 3.0f) + C1 * FMath::Pow(LidAlpha - 1.0f, 2.0f);
	CrateLid->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(LidOpenAngle * Eased)));
	SetCrateGlow(FMath::Clamp(Eased, 0.0f, 1.0f));
	if (Since >= LidStart && !bLidOpenHeard)
	{
		bLidOpenHeard = true;
		if (LidOpenSound && Since < LidStart + 1.0f && GetNetMode() != NM_DedicatedServer)
			UGameplayStatics::PlaySoundAtLocation(this, LidOpenSound, CrateLandLocation, 1.0f, LidOpenPitch);
	}
	if (LidAlpha >= 1.0f && (!HasAuthority() || bCrateLootSpawned)) bCrateSettled = true;
}

void AWellWinchActor::TickCreak(float DeltaSeconds)
{
	if (!Cranker || RopeLength <= MinRopeLength) return;
	NextCreak -= DeltaSeconds;
	if (NextCreak > 0.0f) return;
	NextCreak = FMath::FRandRange(CreakInterval.X, CreakInterval.Y);
	MulticastCreak(FMath::FRandRange(CreakPitch.X, CreakPitch.Y));
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(CrankZone->GetComponentLocation(), CreakRadius, Cranker, EMonsterSoundKind::Creak);
}

void AWellWinchActor::MulticastCreak_Implementation(float Pitch)
{
	if (!CreakSound || GetNetMode() == NM_DedicatedServer) return;
	UGameplayStatics::PlaySoundAtLocation(this, CreakSound, CrankZone->GetComponentLocation(), 1.0f, Pitch, 0.0f,
		nullptr, nullptr, nullptr);
	// 낡은 나무가 삐걱이는 소리를 작게 같이 깝니다
	if (CreakWoodSound)
		UGameplayStatics::PlaySoundAtLocation(this, CreakWoodSound, CrankZone->GetComponentLocation(), CreakWoodVolume, FMath::FRandRange(0.9f, 1.1f));
}

void AWellWinchActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWellWinchActor, RopeLength);
	DOREPLIFETIME(AWellWinchActor, Cranker);
	DOREPLIFETIME(AWellWinchActor, CrateState);
	DOREPLIFETIME(AWellWinchActor, CrateLandLocation);
	DOREPLIFETIME(AWellWinchActor, CrateLandYaw);
	DOREPLIFETIME(AWellWinchActor, CrateDropTime);
	DOREPLIFETIME(AWellWinchActor, bLocked);
	DOREPLIFETIME(AWellWinchActor, LeashGhost);
}

FText AWellWinchActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Interaction", "WellCrank", "꾹 눌러 손잡이 돌리기");
}

bool AWellWinchActor::StartCrankOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || bLocked || !IsValid(Character) || Character->IsOutOfPlay()) return false;
	if (Cranker && Cranker != Character) return false;
	if (!Cranker) NextCreak = FMath::FRandRange(CreakInterval.X, CreakInterval.Y) * 0.5f;
	if (FVector::Dist(Character->GetActorLocation(), CrankZone->GetComponentLocation()) > CrankReach) return false;
	Cranker = Character;
	ForceNetUpdate();
	return true;
}

void AWellWinchActor::StopCrankOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || Cranker != Character) return;
	Cranker = nullptr;
	ForceNetUpdate();
}

void AWellWinchActor::SetRopeLengthOnServer(float Length)
{
	if (!HasAuthority()) return;
	RopeLength = FMath::Clamp(Length, MinRopeLength, MaxRopeLength);
}

FVector AWellWinchActor::GetRopeEnd() const
{
	const float Length = DrawnLength >= 0.0f ? DrawnLength : RopeLength;
	return GetActorTransform().TransformPosition(HangingRopeTop - FVector(0.0f, 0.0f, Length));
}

void AWellWinchActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 귀신이 손잡이를 낚아챈 동안은 손잡이를 볼 수도 잡을 수도 없습니다(모든 컴퓨터에서). 감던 사람도 이걸로 손을 놓습니다
	const ECollisionResponse ZoneResponse = bLocked ? ECR_Ignore : ECR_Block;
	if (CrankZone->GetCollisionResponseToChannel(ECC_Visibility) != ZoneResponse)
		CrankZone->SetCollisionResponseToChannel(ECC_Visibility, ZoneResponse);

	if (HasAuthority())
	{
		// 쓰러지거나 손잡이에서 멀어지면 놓은 것으로 봅니다.
		if (Cranker && (!IsValid(Cranker) || Cranker->IsOutOfPlay()
			|| FVector::Dist(Cranker->GetActorLocation(), CrankZone->GetComponentLocation()) > CrankReach))
		{
			Cranker = nullptr;
			ForceNetUpdate();
		}
		const float Speed = bLocked ? ReelSpeed : Cranker ? -WindSpeed : UnwindSpeed;
		RopeLength = FMath::Clamp(RopeLength + Speed * DeltaSeconds, MinRopeLength, MaxRopeLength);
		TickCreak(DeltaSeconds);
		if (CrateState == EWellCrateState::Hanging && RopeLength <= MinRopeLength) DropCrateOnServer();
	}
	TickCrateDrop();

	// 상자가 매달린 동안 줄이 가끔 흔들립니다(컴퓨터마다 따로, 보이기만 함)
	bool bSwaying = false;
	if (CrateState == EWellCrateState::Hanging)
	{
		if (SwayTime >= 0.0f)
		{
			SwayTime += DeltaSeconds;
			if (SwayTime > SwayDuration) { SwayTime = -1.0f; NextSway = FMath::FRandRange(SwayInterval.X, SwayInterval.Y); }
			bSwaying = true;
		}
		else if ((NextSway -= DeltaSeconds) <= 0.0f)
		{
			SwayTime = 0.0f;
			SwayYaw = FMath::FRandRange(0.0f, 360.0f);
			bSwaying = true;
		}
	}
	else if (SwayTime >= 0.0f)
	{
		SwayTime = -1.0f;
		bSwaying = true;
	}

	// 다른 컴퓨터는 복제된 길이를 감는 속도 그대로 따라가서 손잡이가 끊기지 않고 돕니다.
	const float Drawn = DrawnLength < 0.0f ? RopeLength
		: FMath::FInterpConstantTo(DrawnLength, RopeLength, DeltaSeconds, FMath::Max3(WindSpeed, UnwindSpeed, ReelSpeed) * 1.5f + 1.0f);
	if (Drawn != DrawnLength || bSwaying || IsValid(LeashGhost) || bNooseShown) ApplyLength(Drawn);
	UpdateMouthGlow(DeltaSeconds);

	// 줄이 소리보다 일찍 바닥에 닿으면(조금만 감겨 있었으면) 풀리는 소리도 거기서 끊습니다. 끝까지 풀렸으면 멈추는 쿵 소리까지 둡니다
	if (RopeRunAudio && Drawn >= MaxRopeLength - 1.0f)
	{
		if (RopeRunAudio->IsPlaying() && GetWorld()->GetTimeSeconds() - RopeRunStart < RopeRunSound->GetDuration() - 0.4f)
			RopeRunAudio->FadeOut(0.12f, 0.0f);
		RopeRunAudio = nullptr;
	}
}

bool AWellWinchActor::PlaceNoose(FVector& OutKnot, TArray<FTransform>& Pieces) const
{
	// 올가미는 매달린 사람 목에, 아무도 안 매달렸으면 나와 있는 귀신 목에 감깁니다
	const USkeletalMeshComponent* Body = IsValid(LeashGhost) ? LeashGhost->GetHangedBody() : nullptr;
	FName NeckBone = NooseNeckBone, HeadBone = NooseHeadBone;
	float Along = NooseAlongNeck, Radius = NooseRadius;
	if (!Body && IsValid(LeashGhost) && !LeashGhost->IsHidden() && !LeashGhost->IsBlinkedOut())
	{
		Body = LeashGhost->GetBodyMesh();
		NeckBone = GhostNooseNeckBone;
		HeadBone = GhostNooseHeadBone;
		Along = GhostNooseAlongNeck;
		Radius = GhostNooseRadius;
	}
	if (!Body || Body->GetBoneIndex(NeckBone) == INDEX_NONE || Body->GetBoneIndex(HeadBone) == INDEX_NONE) return false;

	// 목 뼈에서 머리 뼈로 가는 방향을 축으로 같은 줄 토막을 둥글게 이어 고리를 만들고, 매듭은 목 뒤쪽에 둡니다
	const FTransform& Actor = GetActorTransform();
	const FVector NeckBottom = Actor.InverseTransformPosition(Body->GetBoneLocation(NeckBone));
	const FVector NeckTop = Actor.InverseTransformPosition(Body->GetBoneLocation(HeadBone));
	const FVector Axis = (NeckTop - NeckBottom).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector Center = FMath::Lerp(NeckBottom, NeckTop, Along);
	const FVector Forward = Actor.InverseTransformVectorNoScale(Body->GetOwner()->GetActorForwardVector());
	const FVector Back = FVector::VectorPlaneProject(-Forward, Axis).GetSafeNormal(UE_SMALL_NUMBER, -FVector::ForwardVector);
	const FVector Side = FVector::CrossProduct(Axis, Back);

	// 줄 토막은 원점에서 -Z로 뻗으므로, 각 토막을 시작점에 두고 다음 점을 향해 늘립니다
	auto AddPiece = [this, &Pieces](const FVector& From, const FVector& To)
	{
		const FVector Run = To - From;
		if (Run.SizeSquared() < 0.01f) return;
		Pieces.Add(FTransform(FRotationMatrix::MakeFromZ(-Run).ToQuat(), From, FVector(1.0f, 1.0f, Run.Size() / RopeSegmentLength)));
	};
	const int32 Count = FMath::Max(NooseSegments, 3);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float From = 2.0f * PI * Index / Count;
		const float To = 2.0f * PI * (Index + 1) / Count;
		AddPiece(Center + (Back * FMath::Cos(From) + Side * FMath::Sin(From)) * Radius,
			Center + (Back * FMath::Cos(To) + Side * FMath::Sin(To)) * Radius);
	}
	OutKnot = Center + Back * FMath::Max(NooseKnotBack, Radius);
	AddPiece(Center + Back * Radius, OutKnot);
	return true;
}

void AWellWinchActor::ApplyLength(float Length)
{
	DrawnLength = Length;
	const float Wound = MaxRopeLength - Length;

	// 감은 길이만큼 도르래와 드럼이 돕니다(반지름으로 나눈 라디안).
	// 귀신이 낚아채 줄이 확 풀릴 때는 실제로는 초당 10바퀴가 넘어 화면에서 멈춘 듯 보이므로, 한 프레임에 도는 양을 MaxDrawnSpinSpeed로 줄입니다.
	// 못 따라간 만큼은 버립니다. 줄이 멈추면 손잡이도 같이 멈추고, 각도가 감은 길이와 조금 어긋나도 보기에는 차이가 없습니다
	const float CrankTarget = FMath::RadiansToDegrees(Wound / DrumRadius);
	const float PulleyTarget = -FMath::RadiansToDegrees(Wound / PulleyRadius);
	if (!bSpinDrawn)
	{
		bSpinDrawn = true;
		DrawnCrankAngle = CrankTarget;
		DrawnPulleyAngle = PulleyTarget;
	}
	else
	{
		const float MaxStep = MaxDrawnSpinSpeed * GetWorld()->GetDeltaSeconds();
		DrawnCrankAngle += FMath::Clamp(CrankTarget - LastCrankTarget, -MaxStep, MaxStep);
		DrawnPulleyAngle += FMath::Clamp(PulleyTarget - LastPulleyTarget, -MaxStep, MaxStep);
	}
	LastCrankTarget = CrankTarget;
	LastPulleyTarget = PulleyTarget;
	Pulley->SetRelativeRotation(FRotator(DrawnPulleyAngle, 0.0f, 0.0f));
	Crank->SetRelativeRotation(FRotator(0.0f, CrankYaw, DrawnCrankAngle));

	const UStaticMesh* Mesh = Rope->GetStaticMesh();
	if (!Mesh) return;
	TArray<FTransform> Pieces;

	// 흔들림: 도르래에서 아래로 늘어진 줄 전체가 한쪽으로 살짝 기울었다 잦아듭니다
	FQuat Tilt = FQuat::Identity;
	if (SwayTime >= 0.0f && SwayDuration > 0.0f)
	{
		const float Fade = 1.0f - SwayTime / SwayDuration;
		const float Angle = SwayAngle * Fade * Fade * FMath::Sin(SwayTime * 2.0f * PI / 1.6f);
		const FVector Axis = FRotator(0.0f, SwayYaw, 0.0f).RotateVector(FVector::ForwardVector);
		Tilt = FQuat(Axis, FMath::DegreesToRadians(Angle));
	}

	// 귀신이 나와 있으면 늘어진 줄은 도르래에서 귀신 목 올가미의 매듭까지, 사람이 매달려 있으면 그 사람 목의 매듭까지 곧게 이어집니다.
	// 매달린 몸이 버둥거려 목이 움직이면 줄 끝도 매 프레임 따라갑니다
	FVector Knot;
	const bool bHanged = PlaceNoose(Knot, Pieces);
	bNooseShown = bHanged;
	if (bHanged || (IsValid(LeashGhost) && !LeashGhost->IsHidden()))
	{
		const FVector Neck = bHanged ? Knot : GetActorTransform().InverseTransformPosition(LeashGhost->GetNeckLocation());
		const FVector Span = Neck - HangingRopeTop;
		const FQuat Along = FRotationMatrix::MakeFromZ(-Span).ToQuat();
		const float SpanLength = Span.Size();
		for (float Done = 0.0f; Done < SpanLength - 0.5f; Done += RopeSegmentLength)
		{
			const float Piece = FMath::Min(RopeSegmentLength, SpanLength - Done);
			Pieces.Add(FTransform(Along, HangingRopeTop + Span.GetSafeNormal() * Done, FVector(1.0f, 1.0f, Piece / RopeSegmentLength)));
		}
	}
	// 우물 속으로 늘어진 줄: 토막을 위에서부터 이어 붙이고 마지막 토막만 남은 길이로 줄입니다.
	else for (float Done = 0.0f; Done < Length - 0.5f; Done += RopeSegmentLength)
	{
		const float Piece = FMath::Min(RopeSegmentLength, Length - Done);
		Pieces.Add(FTransform(Tilt, HangingRopeTop + Tilt.RotateVector(FVector(0.0f, 0.0f, -Done)), FVector(1.0f, 1.0f, Piece / RopeSegmentLength)));
	}

	// 상자는 뚜껑 고리의 매듭으로 줄 끝에 매달립니다. 땅에 떨어진 뒤로는 TickCrateDrop이 옮깁니다
	if (CrateState == EWellCrateState::Hanging) Crate->SetRelativeTransform(GetHangingCrateTransform(Length, Tilt));

	// 드럼에서 도르래로 올라가는 줄: 한 토막을 그 길이로 늘립니다.
	const FVector From = Crank->GetRelativeLocation() + FRotator(0.0f, CrankYaw, 0.0f).RotateVector(DrumRopeTop);
	const FVector Run = PulleyRopeTop - From;
	Pieces.Add(FTransform(FRotationMatrix::MakeFromZ(-Run).ToQuat(), From, FVector(1.0f, 1.0f, Run.Size() / RopeSegmentLength)));

	if (Rope->GetInstanceCount() != Pieces.Num())
	{
		Rope->ClearInstances();
		Rope->AddInstances(Pieces, false);
	}
	else
	{
		Rope->BatchUpdateInstancesTransforms(0, Pieces, false, true);
	}
}
