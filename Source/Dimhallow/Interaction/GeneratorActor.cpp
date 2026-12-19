#include "GeneratorActor.h"
#include "Match/SubMission.h"
#include "Interaction/RepairLoopSound.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/LightSourceComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Net/UnrealNetwork.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/LightComponent.h"
#include "Engine/Level.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Interaction/GeneratorBatteryBox.h"
#include "Items/BatteryItem.h"
#include "Inventory/InventoryComponent.h"
#include "GameFramework/GameStateBase.h"

AGeneratorActor::AGeneratorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// 생성 맵은 발전기끼리 수백 m 떨어져 있어서, 멀리 있는 플레이어도 켜짐 상태를 바로 받도록 항상 보냅니다(맵에 몇 개뿐이라 부담이 없습니다)
	bAlwaysRelevant = true;
	SetReplicateMovement(false);

	// 받침틀이 바닥에 놓인 뿌리이고, 엔진 본체는 고무 받침 위에서 따로 떨립니다. 플라이휠·로커암·배기 덮개는 본체에 붙어 함께 떨리며 각자 움직입니다.
	// 길이 방향이 X(엔진이 -X, 발전부가 +X), 수리하는 쪽이 -Y입니다.
	auto Part = [this](const TCHAR* Name, const TCHAR* Mesh, USceneComponent* Parent, const FVector& Where)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		if (Parent) C->SetupAttachment(Parent);
		C->SetRelativeLocation(Where);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
		C->SetCollisionProfileName(TEXT("NoCollision"));
		C->SetCanEverAffectNavigation(false);
		return C;
	};
	GeneratorMesh = Part(TEXT("GeneratorMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_Skid.SM_Gen_Skid"), nullptr, FVector::ZeroVector);
	SetRootComponent(GeneratorMesh);
	GeneratorMesh->SetCollisionProfileName(TEXT("BlockAll"));
	GeneratorMesh->SetCanEverAffectNavigation(true);
	BodyMesh = Part(TEXT("BodyMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_Body.SM_Gen_Body"), GeneratorMesh, FVector::ZeroVector);
	BodyMesh->SetCollisionProfileName(TEXT("BlockAll"));
	// the engine shakes on its mounts every frame while it runs; if it shaped the navmesh, every shake would send the tiles
	// around it for rebuilding, and with the generators running the rebuilding never ended and no new ground got a navmesh.
	// The skid below it, which never moves, keeps monsters off the generator
	BodyMesh->SetCanEverAffectNavigation(false);
	FlywheelMesh = Part(TEXT("FlywheelMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_Flywheel.SM_Gen_Flywheel"), BodyMesh, FVector(-100, 0, 58));
	const float RockerX[] = { -70.0f, -50.0f, -30.0f, -10.0f };
	for (int32 Index = 0; Index < 4; ++Index)
		RockerMeshes.Add(Part(*FString::Printf(TEXT("RockerMesh%d"), Index), TEXT("/Game/Generator/Meshes/SM_Gen_Rocker.SM_Gen_Rocker"), BodyMesh, FVector(RockerX[Index], 0, 108)));
	ExhaustCapMesh = Part(TEXT("ExhaustCapMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_ExhaustCap.SM_Gen_ExhaustCap"), BodyMesh, FVector(-45, 38, 190));
	BulbMesh = Part(TEXT("BulbMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_Bulb.SM_Gen_Bulb"), GeneratorMesh, FVector(74, 28, 226));
	BulbMesh->SetCastShadow(false);
	BulbLitMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/Instances/MI_Lamp_BulbWarm.MI_Lamp_BulbWarm"));
	BulbOffMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/Instances/MI_Exit_LampOff.MI_Exit_LampOff"));

	// 제어함 계기판 바늘 두 개. 계기판은 -Y를 보고, 바늘은 Y축을 돌며 움직입니다.
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Needle = Part(*FString::Printf(TEXT("NeedleMesh%d"), Index), TEXT("/Game/Generator/Meshes/SM_Gen_Needle.SM_Gen_Needle"),
			BodyMesh, FVector(Index == 0 ? 52.0f : 70.0f, -18.6f, 104.0f));
		Needle->SetCastShadow(false);
		NeedleMeshes.Add(Needle);
	}
	// 계기판 상자: 배터리를 넣는 곳. 뚜껑은 상자 뒤쪽 윗모서리 경첩에 달려 있고, 넣은 배터리는 상자 안에 보입니다
	PanelLid = Part(TEXT("PanelLid"), TEXT("/Game/Generator/Meshes/SM_Gen_PanelLid.SM_Gen_PanelLid"), BodyMesh, FVector(62, 17, 114));
	InstalledBattery = Part(TEXT("InstalledBattery"), TEXT("/Game/Items/Meshes/SM_Item_Battery.SM_Item_Battery"), BodyMesh, FVector(62, 0, 92.4));
	InstalledBattery->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLidClose(TEXT("/Game/Audio/Interaction/Generator_LidClose.Generator_LidClose"));
	if (DefaultLidClose.Succeeded()) LidCloseSound = DefaultLidClose.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultBatteryInsert(TEXT("/Game/Audio/Interaction/Generator_BatteryInsert.Generator_BatteryInsert"));
	if (DefaultBatteryInsert.Succeeded()) BatteryInsertSound = DefaultBatteryInsert.Object;
	// 기둥 꼭대기의 회전 경광등. 가동되면 돌면서 주황빛을 휘두릅니다.
	BeaconMesh = Part(TEXT("BeaconMesh"), TEXT("/Game/Generator/Meshes/SM_Gen_Beacon.SM_Gen_Beacon"), GeneratorMesh, FVector(107, 41.5, 247.5));
	BeaconPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BeaconPivot"));
	BeaconPivot->SetupAttachment(BeaconMesh);
	BeaconPivot->SetRelativeLocation(FVector(0, 0, 8));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		USpotLightComponent* Beam = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("BeaconLight%d"), Index));
		Beam->SetupAttachment(BeaconPivot);
		Beam->SetRelativeRotation(FRotator(-12.0f, Index * 180.0f, 0.0f));
		Beam->SetIntensityUnits(ELightUnits::Candelas);
		Beam->SetIntensity(BeaconIntensity);
		Beam->SetAttenuationRadius(2500.f);
		Beam->SetInnerConeAngle(8.f);
		Beam->SetOuterConeAngle(22.f);
		Beam->SetLightColor(BeaconColor);
		Beam->SetCastShadows(false);
		Beam->SetVisibility(false);
		BeaconLights.Add(Beam);
	}

	// 제어함 위 표시등: 고장은 빨강, 가동은 초록
	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(BodyMesh);
	StatusLight->SetRelativeLocation(FVector(62, 0, 118));
	StatusLight->SetIntensity(300);
	StatusLight->SetAttenuationRadius(120);
	StatusLight->SetLightColor(FLinearColor::Red);
	StatusLight->SetCastShadows(false);
	// 작업등 불빛. 빛 괴물이 보는 빛이 이것이라, 켜져 있는 동안(수리 중, 가동 후) 괴물이 반응합니다.
	RepairLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RepairLight"));
	RepairLight->SetupAttachment(BulbMesh);
	RepairLight->SetRelativeLocation(FVector(0, 0, -7));
	RepairLight->SetIntensityUnits(ELightUnits::Candelas);
	RepairLight->SetIntensity(RepairLightIntensity);
	RepairLight->SetAttenuationRadius(900.f);
	RepairLight->SetLightColor(FLinearColor(1.f, 0.62f, 0.25f));
	RepairLight->SetVisibility(false);
	// 수리하는 동안만 작업등에서 엔진 헤드로 내리비추는 조명. 그림자를 만들지 않아 손과 엔진이 어두운 칠 위에서도 보입니다.
	RepairWorkLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("RepairWorkLight"));
	RepairWorkLight->SetupAttachment(GeneratorMesh);
	{
		const FVector From(74, 28, 216), To(-40, -20, 105);
		RepairWorkLight->SetRelativeLocation(From);
		RepairWorkLight->SetRelativeRotation((To - From).Rotation());
	}
	RepairWorkLight->SetIntensityUnits(ELightUnits::Candelas);
	RepairWorkLight->SetIntensity(RepairWorkLightIntensity);
	RepairWorkLight->SetAttenuationRadius(450.f);
	RepairWorkLight->SetInnerConeAngle(18.f);
	RepairWorkLight->SetOuterConeAngle(38.f);
	RepairWorkLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.38f));
	RepairWorkLight->SetCastShadows(false);
	RepairWorkLight->SetVisibility(false);
	RepairAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("RepairAudio"));
	RepairAudio->SetupAttachment(BodyMesh);
	RepairAudio->SetRelativeLocation(FVector(-40, 0, 100));
	RepairAudio->bAutoActivate = false;
	RepairAudio->bOverrideAttenuation = true;
	PoweredAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("PoweredAudio"));
	PoweredAudio->SetupAttachment(BodyMesh);
	PoweredAudio->SetRelativeLocation(FVector(-40, 0, 100));
	PoweredAudio->bAutoActivate = false;
	PoweredAudio->bOverrideAttenuation = true;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultStart(TEXT("/Game/Audio/Environment/Generator_Ignition.Generator_Ignition"));
	if (DefaultStart.Succeeded()) StartSound = DefaultStart.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultRunning(TEXT("/Game/Audio/Environment/Generator_Running.Generator_Running"));
	if (DefaultRunning.Succeeded()) RunningSound = DefaultRunning.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultRepair(TEXT("/Game/Audio/Interaction/Generator_RepairLoop.Generator_RepairLoop"));
	if (DefaultRepair.Succeeded()) RepairSound = DefaultRepair.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSuccess(TEXT("/Game/Audio/Interaction/Generator_CheckSuccess.Generator_CheckSuccess"));
	if (DefaultSuccess.Succeeded()) CheckSuccessSound = DefaultSuccess.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultFail(TEXT("/Game/Audio/Interaction/Generator_Explode.Generator_Explode"));
	if (DefaultFail.Succeeded()) FailSound = DefaultFail.Object;
	RepairNoise = CreateDefaultSubobject<USoundSourceComponent>(TEXT("RepairNoise"));
	RepairLightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("RepairLightSource"));
	RepairLightSource->TargetLightName = TEXT("RepairLight");
	RepairLightSource->bIgnoreAfterAttack = false;

	// 연기와 불꽃. 연기는 위로 피어오르게 회전을 따라가지 않습니다.
	ExhaustSmoke = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ExhaustSmoke"));
	ExhaustSmoke->SetupAttachment(BodyMesh);
	ExhaustSmoke->SetRelativeLocation(FVector(-38, 38, 192));
	ExhaustSmoke->SetAutoActivate(false);
	ExhaustSmoke->SetUsingAbsoluteRotation(true);
	ExhaustSmoke->SetAsset(LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/NiagaraExamples/FX_Smoke/NS_Chimney_Smoke.NS_Chimney_Smoke")));
	FailSparks = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FailSparks"));
	FailSparks->SetupAttachment(BodyMesh);
	FailSparks->SetRelativeLocation(FVector(-40, 0, 112));
	FailSparks->SetAutoActivate(false);
	FailSparks->SetUsingAbsoluteRotation(true);
	FailSparks->SetAsset(LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/NiagaraExamples/FX_Sparks/NS_Spark_Burst.NS_Spark_Burst")));
	StartSparks = CreateDefaultSubobject<UNiagaraComponent>(TEXT("StartSparks"));
	StartSparks->SetupAttachment(BodyMesh);
	StartSparks->SetRelativeLocation(FVector(62, -20, 112));
	StartSparks->SetAutoActivate(false);
	StartSparks->SetUsingAbsoluteRotation(true);
	StartSparks->SetAsset(FailSparks->GetAsset());
	FailSmoke = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FailSmoke"));
	FailSmoke->SetupAttachment(BodyMesh);
	FailSmoke->SetRelativeLocation(FVector(-40, 0, 110));
	FailSmoke->SetAutoActivate(false);
	FailSmoke->SetUsingAbsoluteRotation(true);
	FailSmoke->SetAsset(ExhaustSmoke->GetAsset());

	// 수리하는 자리는 넷입니다: 열린 헤드 앞(-Y)에 둘, 뒤(+Y)에 둘이 나란히 서서 헤드 테두리를 반씩 잡습니다.
	// 캡슐 반지름이 55cm라 나란히 선 두 사람이 겹치지 않게 110cm 떨어뜨립니다. 헤드 가운데(X -40)를 사이에 둡니다.
	auto Spot = [this](const TCHAR* Name, const FVector& Where, float Yaw)
	{
		USceneComponent* C = CreateDefaultSubobject<USceneComponent>(Name);
		C->SetupAttachment(GeneratorMesh);
		C->SetRelativeLocation(Where);
		C->SetRelativeRotation(FRotator(0, Yaw, 0));
		return C;
	};
	RepairSpot = Spot(TEXT("RepairSpot"), FVector(-95, -82, 0), 90);
	RepairSpot2 = Spot(TEXT("RepairSpot2"), FVector(15, -82, 0), 90);
	RepairSpot3 = Spot(TEXT("RepairSpot3"), FVector(-95, 84, 0), -90);
	RepairSpot4 = Spot(TEXT("RepairSpot4"), FVector(15, 84, 0), -90);
	RepairSpots = { RepairSpot, RepairSpot2, RepairSpot3, RepairSpot4 };
	RepairHandLeft = CreateDefaultSubobject<USceneComponent>(TEXT("RepairHandLeft"));
	RepairHandLeft->SetupAttachment(BodyMesh);
	// 헤드(+Y)를 바라보면 -X가 오른쪽입니다.
	RepairHandLeft->SetRelativeLocation(FVector(-22, -27, 119));
	RepairHandRight = CreateDefaultSubobject<USceneComponent>(TEXT("RepairHandRight"));
	RepairHandRight->SetupAttachment(BodyMesh);
	RepairHandRight->SetRelativeLocation(FVector(-58, -27, 119));
}

void AGeneratorActor::BeginPlay()
{
	Super::BeginPlay();
	// the bulb's model carries its height in its own geometry, so the light is put where the bulb is drawn rather than where its
	// component sits. Otherwise the lamp shone from the ground and the pad hid it from light monsters
	if (BulbMesh->GetStaticMesh()) RepairLight->SetWorldLocation(BulbMesh->Bounds.Origin - FVector(0, 0, 7));
	RepairNoise->Radius = RepairNoiseRadius;
	RepairAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(RepairNoiseRadius);
	if (GetNetMode() != NM_DedicatedServer)
		RepairAudio->SetSound(RepairSound ? RepairSound.Get() : NewObject<URepairLoopSound>(this));
	OnRep_Repairing();
	PoweredAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(PoweredSoundRadius);
	PoweredAudio->OnAudioFinished.AddDynamic(this, &AGeneratorActor::OnPoweredAudioFinished);
	if (GetNetMode() != NM_DedicatedServer) PoweredAudio->SetSound(RunningSound);
	RefreshPoweredAudio();
	NeedleAngle = IsPowered() ? NeedleRunAngle : NeedleDeadAngle;
	// 배터리 상자: 서버가 상호작용 대상을 만들어 상자에 붙입니다. 처음부터 들어 있던 발전기(나중에 들어온 플레이어)는 뚜껑이 닫힌 채 보입니다
	if (HasAuthority() && bRequiresBattery && !BatteryBox)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector BoxCentre = BodyMesh->GetComponentTransform().TransformPosition(FVector(62, 0, 102));
		BatteryBox = GetWorld()->SpawnActor<AGeneratorBatteryBox>(AGeneratorBatteryBox::StaticClass(), BoxCentre, GetActorRotation(), Spawn);
		if (BatteryBox)
		{
			BatteryBox->AttachToComponent(BodyMesh, FAttachmentTransformRules::KeepWorldTransform);
			BatteryBox->Setup(this, FVector(22.0f, 19.0f, 14.0f));
		}
	}
	bLidClangPlayed = bInsertClickPlayed = bBatteryInstalled;
	OnRep_Battery();
	UpdateLid();
	// 처음 볼 때 이미 켜져 있던 발전기(나중에 들어온 플레이어)는 시동 연출 없이 켜진 모습으로 보입니다.
	bSeenPowered = IsPowered();
	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/M_MapGen_Emissive.M_MapGen_Emissive")))
	{
		BeaconLitMaterial = UMaterialInstanceDynamic::Create(Emissive, this);
		BeaconLitMaterial->SetVectorParameterValue(TEXT("Color"), BeaconColor);
		BeaconLitMaterial->SetScalarParameterValue(TEXT("Intensity"), 30.0f);
	}
	GatherPoweredLights();
}

void AGeneratorActor::RefreshPoweredAudio()
{
	// 시작 전에 받은 상태는 BeginPlay에서 소리를 정한 뒤 다시 처리합니다.
	if (!PoweredAudio->Sound || !IsPowered() || PoweredAudio->IsPlaying() || GetWorldTimerManager().IsTimerActive(RunningSoundTimer)) return;
	// 눈앞에서 켜질 때만 시동 소리부터 냅니다. 이미 켜진 발전기(나중에 들어온 플레이어)는 돌아가는 소리만 냅니다.
	const float StartLength = StartSound ? StartSound->GetDuration() : 0.0f;
	if (StartLength > 0.0f && StartLength < INDEFINITELY_LOOPING_DURATION && HasActorBegunPlay())
	{
		// 시동 소리는 따로 내고, 끝나는 순간에 돌아가는 소리를 시작해 끊김 없이 이어 붙입니다.
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = PoweredAudio->AttenuationOverrides;
		UGameplayStatics::SpawnSoundAttached(StartSound, PoweredAudio, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, 1.f, 1.f, 0.f, Attenuation);
		GetWorldTimerManager().SetTimer(RunningSoundTimer, this, &AGeneratorActor::StartRunningSound, StartLength, false);
		return;
	}
	StartRunningSound();
}

void AGeneratorActor::StartRunningSound()
{
	if (IsPowered() && PoweredAudio->Sound && !PoweredAudio->IsPlaying()) PoweredAudio->Play();
}

void AGeneratorActor::OnPoweredAudioFinished()
{
	// 반복 재생 에셋이면 여기 오지 않습니다. 반복이 꺼진 에셋으로 바꿔도 계속 돌아가게 합니다.
	if (IsPowered() && PoweredAudio->Sound) PoweredAudio->Play();
}

void AGeneratorActor::RefreshRepairEffects()
{
	if (!HasAuthority()) return;
	const bool bActive = !IsPowered() && !Repairers.IsEmpty();
	RepairNoise->SetPlaying(bActive);
	if (bRepairing == bActive) return;
	bRepairing = bActive;
	OnRep_Repairing();
	ForceNetUpdate();
}

void AGeneratorActor::OnRep_Repairing()
{
	const bool bActive = bRepairing && !IsPowered();
	// 작업등은 수리 중에 깜빡이며 켜지고, 가동되면 계속 켜져 있습니다. 빛 괴물은 이 빛이 켜져 있는 동안 반응합니다.
	RepairLight->SetVisibility(bActive || IsPowered());
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bActive && !RepairAudio->IsPlaying()) RepairAudio->Play();
	else if (!bActive) RepairAudio->Stop();
}

FText AGeneratorActor::GetInteractionText_Implementation() const
{
	return IsPowered() ? NSLOCTEXT("Generator", "Powered", "발전기 가동 완료") : NSLOCTEXT("Generator", "Repair", "발전기 수리");
}

bool AGeneratorActor::CanRepair(const ADimhallowCharacter* Character) const
{
	if (!IsValid(Character) || !Character->CanPlay() || Character->IsActorBeingDestroyed() || IsActorBeingDestroyed() || IsPowered()) return false;
	// 배터리를 넣기 전에는 고칠 수 없습니다
	if (!HasBattery()) return false;
	// 배터리를 안고 있으면 손이 비지 않아 고칠 수 없습니다
	const UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	if (Inventory && Inventory->IsHoldingHeavyItem()) return false;
	const APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || PC->GetPawn() != Character || PC->IsLookInputIgnored()) return false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairRange), false, Character);
	const FVector Eye = Character->GetPawnViewLocation();
	return GetWorld()->LineTraceSingleByChannel(Hit, Eye, GetActorLocation(), ECC_Visibility, Params)
		&& Hit.GetActor() == this && FVector::Dist(Eye, Hit.ImpactPoint) <= 250.0f;
}

bool AGeneratorActor::HandleInteractionRequest(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !CanRepair(Character)) return false;
	if (Character->GetRepairGenerator() == this) { StopRepair(Character); return true; }
	Character->StopRepairOnServer();
	Repairers.AddUnique(Character);
	Character->BeginRepairOnServer(this);
	RefreshRepairEffects();
	UE_LOG(LogDimhallow, Log, TEXT("[Generator][Server] Repair started: %s / %s"), *GetName(), *Character->GetName());
	return true;
}

void AGeneratorActor::StopRepair(ADimhallowCharacter* Character)
{
	if (!HasAuthority()) return;
	Repairers.Remove(Character);
	if (IsValid(Character) && Character->GetRepairGenerator() == this) Character->ClearRepairOnServer();
	RefreshRepairEffects();
}

void AGeneratorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateMotion(DeltaSeconds);
		UpdateLid();
	}
	if (!HasAuthority() || IsPowered()) return;
	// 복사본을 순회하므로 중단/완료로 원본 배열이 바뀌어도 안전합니다.
	const auto Current = Repairers;
	for (ADimhallowCharacter* Character : Current)
	{
		if (!CanRepair(Character) || Character->GetRepairGenerator() != this) StopRepair(Character);
		else Character->TickRepairOnServer();
	}
	if (Repairers.Num() > 0) SetProgress(RepairProgress + DeltaSeconds * Repairers.Num() / FMath::Max(RepairSeconds, 1.0f));
}

void AGeneratorActor::SetProgress(float Value)
{
	if (!HasAuthority()) return;
	RepairProgress = FMath::Clamp(Value, 0.0f, 1.0f);
	OnRep_Progress();
	if (IsPowered())
	{
		const auto Current = Repairers;
		for (ADimhallowCharacter* Character : Current) StopRepair(Character);
		UE_LOG(LogDimhallow, Log, TEXT("[Generator][Server] Powered: %s"), *GetName());
		USubMission::Notify(this, SubMissionEvents::GeneratorRepaired, this);
		ForceNetUpdate();
	}
}

void AGeneratorActor::ApplySkillResult(int32 Result)
{
	if (!HasAuthority() || IsPowered()) return;
	if (Result == 2) SetProgress(RepairProgress + GreatBonus);
	if (Result == 1 || Result == 2)
	{
		++SuccessCount;
		OnRep_SuccessCount();
	}
	else if (Result == 3)
	{
		SetProgress(RepairProgress - FailurePenalty);
		++FailCount;
		OnRep_FailCount();
	}
	ForceNetUpdate();
}

void AGeneratorActor::OnRep_SuccessCount()
{
	PlayGeneratorSound(CheckSuccessSound);
}

void AGeneratorActor::PlayGeneratorSound(USoundBase* Sound) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(CheckSoundRadius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, BodyMesh->GetComponentLocation(), FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
}

void AGeneratorActor::OnRep_FailCount()
{
	PlayGeneratorSound(FailSound);
	// 펑: 헤드에서 불꽃과 연기가 튀고, 본체가 크게 움찔하며, 작업등이 확 밝아졌다가 잠깐 꺼집니다.
	LastFailTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay()) return;
	Jolt = FMath::Max(Jolt, FailShake);
	if (FailSparks->GetAsset()) FailSparks->Activate(true);
	if (FailSmoke->GetAsset())
	{
		FailSmoke->Activate(true);
		FTimerHandle Off;
		GetWorldTimerManager().SetTimer(Off, FTimerDelegate::CreateWeakLambda(this, [this]() { FailSmoke->Deactivate(); }), 0.6f, false);
	}
}

FTransform AGeneratorActor::GetRepairSpot() const
{
	return RepairSpot->GetComponentTransform();
}

FTransform AGeneratorActor::GetRepairSpotAt(int32 Index) const
{
	return RepairSpots.IsValidIndex(Index) && RepairSpots[Index] ? RepairSpots[Index]->GetComponentTransform() : GetRepairSpot();
}

void AGeneratorActor::GetRepairHandTargets(FVector& OutLeft, FVector& OutRight) const
{
	OutLeft = RepairHandLeft->GetComponentLocation();
	OutRight = RepairHandRight->GetComponentLocation();
}

void AGeneratorActor::GetRepairHandTargetsFrom(const FVector& From, FVector& OutLeft, FVector& OutRight, FVector& OutInto, FVector& OutAlong) const
{
	// 손 자리 둘은 수리 자리 쪽(-Y) 테두리에 있습니다. 헤드 가운데에서 그 사람이 선 쪽의 테두리를 고르고,
	// 테두리를 따라 그 사람 앞 부분에 두 손을 벌립니다. 나란히 선 두 사람은 테두리를 반씩 잡고, 맞은편 사람은 반대쪽 테두리를 잡습니다.
	const FTransform& Frame = RepairHandLeft->GetAttachParent() ? RepairHandLeft->GetAttachParent()->GetComponentTransform() : GetActorTransform();
	const FVector LeftLocal = Frame.InverseTransformPosition(RepairHandLeft->GetComponentLocation());
	const FVector RightLocal = Frame.InverseTransformPosition(RepairHandRight->GetComponentLocation());
	const FVector RimMid = (LeftLocal + RightLocal) * 0.5f;
	const float HalfSpread = FVector::Dist2D(LeftLocal, RightLocal) * 0.5f;
	const FVector2D Head(RimMid.X, RimMid.Y + RepairHeadHalfSize.Y);
	const FVector FromLocal = Frame.InverseTransformPosition(From);
	FVector2D Side = FVector2D(FromLocal.X, FromLocal.Y) - Head;
	if (!Side.Normalize()) Side = FVector2D(0.0f, -1.0f);
	// 앞뒤(Y) 테두리인지 양 끝(X) 테두리인지는 그쪽으로 그은 선이 먼저 닿는 쪽입니다
	const bool bLongSide = FMath::Abs(Side.Y) * RepairHeadHalfSize.X >= FMath::Abs(Side.X) * RepairHeadHalfSize.Y;
	const float Out = bLongSide ? FMath::Sign(Side.Y) : FMath::Sign(Side.X);
	// 테두리를 따라가는 방향은 그쪽에 선 사람의 왼쪽입니다
	const FVector2D Along = bLongSide ? FVector2D(-Out, 0.0f) : FVector2D(0.0f, Out);
	const FVector2D Normal = bLongSide ? FVector2D(0.0f, Out) : FVector2D(Out, 0.0f);
	const float EdgeHalf = bLongSide ? RepairHeadHalfSize.X : RepairHeadHalfSize.Y;
	const FVector2D EdgeMid = Head + Normal * (bLongSide ? RepairHeadHalfSize.Y : RepairHeadHalfSize.X);
	// 그 사람 바로 앞의 테두리 지점. 테두리 끝 쪽에 선 사람도 두 손이 다 테두리에 올라가게 안쪽으로 당깁니다
	const float Offset = FVector2D::DotProduct(FVector2D(FromLocal.X, FromLocal.Y) - EdgeMid, Along);
	const float Nearest = FMath::Clamp(Offset, -EdgeHalf, EdgeHalf);
	const float Half = FMath::Clamp(EdgeHalf - FMath::Abs(Nearest), FMath::Min(RepairHandMinHalfSpread, EdgeHalf), HalfSpread);
	const float Centre = FMath::Clamp(Nearest, -EdgeHalf + Half, EdgeHalf - Half);
	const FVector2D Rim2D = EdgeMid + Along * Centre;
	const FVector Rim(Rim2D.X, Rim2D.Y, RimMid.Z);
	const FVector Along3(Along.X, Along.Y, 0.0f);
	OutLeft = Frame.TransformPosition(Rim + Along3 * Half);
	OutRight = Frame.TransformPosition(Rim - Along3 * Half);
	OutInto = Frame.TransformVectorNoScale(FVector(-Normal.X, -Normal.Y, 0.0f)).GetSafeNormal();
	OutAlong = Frame.TransformVectorNoScale(Along3).GetSafeNormal();
}

void AGeneratorActor::GatherPoweredLights()
{
	// 이 발전기가 있는 모듈 안에서 태그가 붙은 액터의 조명(마당 가로등 등)을 찾아, 꺼진 동안 어둡게 둡니다.
	PoweredLights.Reset();
	PoweredLightIntensities.Reset();
	if (!bPoweredLightsBounce)
		for (USpotLightComponent* Beam : BeaconLights) if (Beam) Beam->SetAffectGlobalIllumination(false);
	const ULevel* Level = GetLevel();
	if (!Level || PoweredLightTag.IsNone()) return;
	for (AActor* Actor : Level->Actors)
	{
		if (!Actor || Actor == this || !Actor->ActorHasTag(PoweredLightTag)) continue;
		TArray<ULightComponent*> Lights;
		Actor->GetComponents(Lights);
		for (ULightComponent* Light : Lights)
		{
			// 켜지는 순간 간접광을 다시 계산하느라 끊기지 않게, 반사광은 기본으로 끕니다
			if (!bPoweredLightsBounce) Light->SetAffectGlobalIllumination(false);
			PoweredLights.Add(Light);
			PoweredLightIntensities.Add(Light->Intensity);
			if (!IsPowered()) Light->SetVisibility(false);
		}
	}
}

void AGeneratorActor::SetBulbLit(bool bLit)
{
	if (bBulbLit == bLit) return;
	bBulbLit = bLit;
	if (UMaterialInterface* Material = bLit ? BulbLitMaterial.Get() : BulbOffMaterial.Get()) BulbMesh->SetMaterial(0, Material);
}

void AGeneratorActor::Cough(float Strength)
{
	Jolt = FMath::Max(Jolt, CoughShake * Strength);
	EngineSpeed = FMath::Max(EngineSpeed, CoughSpin * Strength);
	if (ExhaustSmoke->GetAsset())
	{
		ExhaustSmoke->Activate(!ExhaustSmoke->IsActive());
		SmokeOffTime = GetWorld()->GetTimeSeconds() + 0.35f;
	}
}

void AGeneratorActor::UpdateMotion(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bPowered = IsPowered();
	const bool bBeingRepaired = bRepairing && !bPowered;
	// 눈앞에서 켜지는 순간부터 시동 연출을 시작합니다.
	if (bPowered && !bSeenPowered)
	{
		bSeenPowered = true;
		StartedAt = Now;
		bStartSparked = false;
		StartJolts = 0;
	}
	const float SinceStart = StartedAt >= 0.0 ? static_cast<float>(Now - StartedAt) : 100.0f;
	const bool bStarting = SinceStart < StartupTime;

	// 가동 중이면 회전이 서서히 올라가고, 아니면 관성으로 서서히 멈춥니다.
	const float Target = bPowered ? 1.0f : 0.0f;
	// 시동이 걸리는 동안은 회전이 확 올라갑니다.
	EngineSpeed = EngineSpeed < Target ? FMath::Min(Target, EngineSpeed + SpinUpRate * (bStarting ? 2.5f : 1.0f) * DeltaSeconds)
		: FMath::Max(Target, EngineSpeed - SpinDownRate * DeltaSeconds);

	// 수리 중에는 시동이 걸릴 듯 말 듯 쿨럭입니다. 진행될수록 자주, 세게 쿨럭입니다.
	if (bBeingRepaired)
	{
		if (NextCoughTime <= 0.0f) NextCoughTime = Now + FMath::FRandRange(0.5f, 1.5f);
		if (Now >= NextCoughTime)
		{
			Cough(0.6f + 0.4f * RepairProgress);
			const float Interval = FMath::Lerp(CoughIntervalStart, CoughIntervalEnd, RepairProgress);
			NextCoughTime = Now + Interval * FMath::FRandRange(0.7f, 1.3f);
		}
	}
	else NextCoughTime = 0.0f;

	// 시동: 크게 쿨럭이며 검은 연기를 뿜고, 본체가 덜컹덜컹 세 번 튄 뒤 잔잔한 진동으로 안정됩니다. 제어함에서 불꽃이 한 번 튑니다.
	if (bStarting)
	{
		const float JoltTimes[] = { 0.0f, 0.45f, 0.9f };
		const float JoltSizes[] = { 2.2f, 1.6f, 1.0f };
		while (StartJolts < 3 && SinceStart >= JoltTimes[StartJolts])
		{
			Cough(JoltSizes[StartJolts]);
			++StartJolts;
		}
		if (!bStartSparked && SinceStart >= 0.2f)
		{
			bStartSparked = true;
			if (StartSparks->GetAsset()) StartSparks->Activate(true);
		}
	}

	Jolt = FMath::Max(0.0f, Jolt - Jolt * 6.0f * DeltaSeconds - 0.2f * DeltaSeconds);
	FlywheelAngle = FMath::Fmod(FlywheelAngle + EngineSpeed * RunSpinSpeed * DeltaSeconds, 360.0f);
	EnginePhase += EngineSpeed * RockerRate * UE_TWO_PI * DeltaSeconds;

	// 본체는 고무 받침 위에서 잘게 떨리고, 쿨럭이거나 실패하면 크게 움찔합니다.
	const float Shake = EngineSpeed * RunShake + Jolt;
	const FVector Offset(FMath::FRandRange(-1.0f, 1.0f) * Shake, FMath::FRandRange(-1.0f, 1.0f) * Shake, FMath::FRandRange(-0.5f, 1.0f) * Shake * 0.6f);
	const FRotator Tilt(FMath::FRandRange(-1.0f, 1.0f) * Shake * 0.25f, 0.0f, FMath::FRandRange(-1.0f, 1.0f) * Shake * 0.35f);
	BodyMesh->SetRelativeLocationAndRotation(Offset, Tilt);
	FlywheelMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, FlywheelAngle));

	// 로커암은 서로 엇박으로 까딱입니다.
	const float Nod = RockerAngle * FMath::Min(1.0f, EngineSpeed * 1.5f + Jolt * 0.3f);
	for (int32 Index = 0; Index < RockerMeshes.Num(); ++Index)
		RockerMeshes[Index]->SetRelativeRotation(FRotator(0.0f, 0.0f, FMath::Sin(EnginePhase + Index * 2.3f) * Nod));

	// 배기 덮개는 배기에 밀려 들썩이고, 쿨럭이면 확 열립니다.
	const float Lift = FMath::Abs(FMath::Sin(EnginePhase * 0.9f)) * CapLift * EngineSpeed + FMath::Min(1.0f, Jolt / FMath::Max(CoughShake, 0.01f)) * CapCoughLift;
	ExhaustCapMesh->SetRelativeRotation(FRotator(Lift, 0.0f, 0.0f));

	// 연기: 가동 중에는 계속, 수리 중에는 쿨럭일 때만 잠깐
	if (ExhaustSmoke->GetAsset())
	{
		if (bPowered && EngineSpeed > 0.2f && !ExhaustSmoke->IsActive()) ExhaustSmoke->Activate();
		else if (!bPowered && SmokeOffTime > 0.0f && Now >= SmokeOffTime) { ExhaustSmoke->Deactivate(); SmokeOffTime = -1.0f; }
	}

	// 계기판 바늘: 꺼져 있으면 바닥에, 수리할수록 조금씩 올라 쿨럭일 때마다 튀고, 시동이 걸리면 끝까지 치솟았다가 흔들리며 자리를 잡습니다.
	// 배터리가 들어가면 바늘이 툭 튀어 조금 올라간 채 살아 있습니다
	float NeedleTarget = bBatteryInstalled ? NeedleDeadAngle + (NeedleRunAngle - NeedleDeadAngle) * BatteryNeedleShare : NeedleDeadAngle;
	if (bPowered) NeedleTarget = bStarting && SinceStart < 0.35f ? NeedleRunAngle + NeedleOvershoot : NeedleRunAngle;
	else if (bBeingRepaired) NeedleTarget = FMath::Max(NeedleTarget, NeedleDeadAngle + (NeedleRunAngle - NeedleDeadAngle) * 0.5f * RepairProgress);
	NeedleTarget += Jolt * 12.0f;
	// 스프링은 짧은 걸음으로 나눠 계산합니다. 한 프레임이 길게 끊기면(로딩 중 멈춤 등) 한 번에 계산할 때 값이 무한대로 튑니다.
	for (float Left = FMath::Min(DeltaSeconds, 0.5f); Left > 0.0f; Left -= 1.0f / 60.0f)
	{
		const float Step = FMath::Min(Left, 1.0f / 60.0f);
		NeedleSpeed += ((NeedleTarget - NeedleAngle) * 90.0f - NeedleSpeed * 7.0f) * Step;
		NeedleAngle += NeedleSpeed * Step;
	}
	const float Tremble = bPowered ? FMath::Sin(Now * 37.0f) * 1.5f : 0.0f;
	for (int32 Index = 0; Index < NeedleMeshes.Num(); ++Index)
		NeedleMeshes[Index]->SetRelativeRotation(FRotator(NeedleAngle * (Index == 0 ? 1.0f : 0.85f) + Tremble, 0.0f, 0.0f));

	// 회전 경광등: 시동이 걸리고 잠시 뒤부터 돌며 주황빛을 휘두릅니다.
	const bool bBeacon = bPowered && SinceStart >= 0.6f;
	BeaconAngle = FMath::Fmod(BeaconAngle + (bBeacon ? BeaconSpinSpeed * DeltaSeconds : 0.0f), 360.0f);
	BeaconPivot->SetRelativeRotation(FRotator(0.0f, BeaconAngle, 0.0f));
	for (USpotLightComponent* Beam : BeaconLights) Beam->SetVisibility(bBeacon);
	const int32 DomeSlot = BeaconMesh->GetMaterialIndex(TEXT("M_Beacon"));
	if (UMaterialInterface* Dome = bBeacon ? static_cast<UMaterialInterface*>(BeaconLitMaterial.Get()) : BulbOffMaterial.Get())
		if (DomeSlot != INDEX_NONE && BeaconMesh->GetMaterial(DomeSlot) != Dome) BeaconMesh->SetMaterial(DomeSlot, Dome);

	// 마당 조명: 시동이 걸리고 1초쯤 뒤 하나씩 지직거리며 켜집니다.
	for (int32 Index = 0; Index < PoweredLights.Num(); ++Index)
	{
		ULightComponent* Light = PoweredLights[Index];
		if (!Light) continue;
		const float On = SinceStart - 0.9f - Index * 0.35f;
		const bool bFlicker = bStarting && On >= 0.0f && On < 0.6f;
		const bool bLit = bPowered && On >= 0.0f && (!bFlicker || FMath::Fmod(On, 0.15f) > 0.06f);
		Light->SetVisibility(bLit);
		if (bLit) Light->SetIntensity(PoweredLightIntensities[Index] * (bFlicker ? 0.6f : 1.0f));
	}

	// 작업등: 수리 중에는 쿨럭임에 맞춰 깜빡이고, 가동되면 일정하게 켜집니다. 실패하면 확 밝아졌다가 잠깐 꺼집니다.
	const float SinceFail = LastFailTime >= 0.0 ? static_cast<float>(Now - LastFailTime) : 100.0f;
	float Brightness = 0.0f;
	// 가동된 뒤에도 수리할 때와 같은 밝기로, 깜빡임 없이 켜져 있습니다.
	if (bPowered) Brightness = RepairLampBoost * (1.0f - RepairFlicker * 0.5f);
	else if (bBeingRepaired)
		Brightness = RepairLampBoost * ((1.0f - RepairFlicker) + RepairFlicker * FMath::FRand() - FMath::Min(0.6f, Jolt / FMath::Max(CoughShake, 0.01f) * 0.6f));
	if (bBeingRepaired && SinceFail < 0.5f) Brightness = SinceFail < 0.08f ? RepairLampBoost * 1.6f : 0.05f;
	// 시동이 걸리는 순간 작업등이 크게 번쩍했다가 잠깐 죽은 뒤 켜집니다.
	if (bStarting && SinceStart < 0.35f) Brightness = SinceStart < 0.12f ? RepairLampBoost * 2.5f : 0.1f;
	RepairLight->SetIntensity(RepairLightIntensity * FMath::Max(Brightness, 0.02f));
	// 작업 조명도 수리 중에는 작업등과 함께 깜빡이고, 가동된 뒤에는 그대로 켜져 있습니다.
	RepairWorkLight->SetVisibility(bBeingRepaired || bPowered);
	if (bBeingRepaired || bPowered) RepairWorkLight->SetIntensity(RepairWorkLightIntensity * FMath::Clamp(Brightness / FMath::Max(RepairLampBoost, 0.01f), 0.05f, 1.6f));
	SetBulbLit(RepairLight->IsVisible() && Brightness > 0.25f);
}

void AGeneratorActor::OnRep_Progress()
{
	StatusLight->SetLightColor(IsPowered() ? FLinearColor::Green : FLinearColor::Red);
	RepairLight->SetVisibility((bRepairing && !IsPowered()) || IsPowered());
	OnRep_Repairing();
	RefreshPoweredAudio();
}

void AGeneratorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGeneratorActor, RepairProgress);
	DOREPLIFETIME(AGeneratorActor, bBatteryInstalled);
	DOREPLIFETIME(AGeneratorActor, BatteryInstallTime);
	DOREPLIFETIME(AGeneratorActor, bRepairing);
	DOREPLIFETIME(AGeneratorActor, FailCount);
	DOREPLIFETIME(AGeneratorActor, SuccessCount);
}

void AGeneratorActor::EndPlay(const EEndPlayReason::Type Reason)
{
	// 정리 중에 멈춘 소리가 다시 재생되지 않게 합니다.
	PoweredAudio->OnAudioFinished.RemoveAll(this);
	GetWorldTimerManager().ClearTimer(RunningSoundTimer);
	if (HasAuthority())
	{
		const auto Current = Repairers;
		for (ADimhallowCharacter* Character : Current) StopRepair(Character);
	}
	Super::EndPlay(Reason);
}

bool AGeneratorActor::InstallBattery(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !bRequiresBattery || bBatteryInstalled || !IsValid(Character) || !Character->CanPlay()) return false;
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	ABatteryItem* Battery = Inventory ? Cast<ABatteryItem>(Inventory->GetEquippedItem()) : nullptr;
	// 송전탑 전기로 먹통이 된 배터리는 돌아올 때까지 넣을 수 없습니다
	if (!Battery || Battery->IsShorted() || !Inventory->RemoveItem(Battery)) return false;
	// 손에서 상자 안으로 바로 옮겨 놓습니다(동작 없음). 들고 있던 배터리는 없어지고 상자 안의 배터리가 보입니다
	Battery->Destroy();
	bBatteryInstalled = true;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	BatteryInstallTime = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	OnRep_Battery();
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(LidNoiseTimer, this, &AGeneratorActor::ReportLidNoise, LidCloseDelay + LidCloseTime, false);
	UE_LOG(LogDimhallow, Log, TEXT("[Generator][Server] Battery in: %s / %s"), *GetName(), *Character->GetName());
	return true;
}

void AGeneratorActor::DebugInstallBattery()
{
	if (!HasAuthority() || bBatteryInstalled) return;
	bBatteryInstalled = true;
	BatteryInstallTime = -100.0;
	bLidClangPlayed = bInsertClickPlayed = true;
	OnRep_Battery();
	ForceNetUpdate();
}

void AGeneratorActor::OnRep_Battery()
{
	InstalledBattery->SetVisibility(bBatteryInstalled);
	// 배터리가 들어간 뒤에는 상자가 시선을 가로막지 않아야 계기판 쪽을 봐도 발전기 수리 안내가 뜹니다
	TArray<AActor*> Attached;
	GetAttachedActors(Attached);
	for (AActor* Actor : Attached)
		if (AGeneratorBatteryBox* Box = Cast<AGeneratorBatteryBox>(Actor)) Box->RefreshCollision();
}

void AGeneratorActor::ReportLidNoise()
{
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(PanelLid->GetComponentLocation(), LidNoiseRadius, this);
}

void AGeneratorActor::UpdateLid()
{
	// 배터리가 없으면 뒤로 젖혀 열려 있고, 들어가면 잠깐 뒤 처음엔 천천히, 갈수록 빨라지며 닫힙니다(떨어지듯). 닫히는 순간 쾅 소리가 납니다
	float Open = 1.0f;
	if (bBatteryInstalled)
	{
		const AGameStateBase* GameState = GetWorld()->GetGameState();
		const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
		const float T = BatteryInstallTime < 0.0 ? 1.0f : FMath::Clamp(static_cast<float>(Now - BatteryInstallTime - LidCloseDelay) / LidCloseTime, 0.0f, 1.0f);
		Open = 1.0f - T * T;
		// 나중에 들어와 이미 한참 지났으면 소리를 내지 않습니다
		const bool bFresh = BatteryInstallTime >= 0.0 && Now - BatteryInstallTime < LidCloseDelay + LidCloseTime + 0.5;
		if (!bInsertClickPlayed)
		{
			// 배터리가 들어가는 순간 철컥
			bInsertClickPlayed = true;
			if (bFresh && Now - BatteryInstallTime < 0.5) PlayBoxSound(BatteryInsertSound);
		}
		if (T >= 1.0f && !bLidClangPlayed)
		{
			bLidClangPlayed = true;
			if (bFresh) PlayBoxSound(LidCloseSound);
		}
	}
	PanelLid->SetRelativeRotation(FRotator(0.0f, 0.0f, LidOpenAngle * Open));
}

void AGeneratorActor::PlayBoxSound(USoundBase* Sound) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(LidNoiseRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, Sound, PanelLid->GetComponentLocation(), FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, Attenuation);
}
