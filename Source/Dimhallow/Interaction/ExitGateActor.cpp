#include "ExitGateActor.h"
#include "GeneratorActor.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/LightSourceComponent.h"
#include "Interaction/ExitAlarmSound.h"
#include "Interaction/LiftRideSound.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Components/PointLightComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SpotLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "Interaction/ExitKeySlot.h"
#include "Items/KeycardItem.h"
#include "Inventory/InventoryComponent.h"
#include "Match/RoundState.h"

AExitGateActor::AExitGateActor()
{
    bReplicates = true;
    bAlwaysRelevant = true; // 멀리 있는 플레이어와 탈출한 플레이어도 전체 결과를 받습니다.
    PrimaryActorTick.bCanEverTick = true;
    // 해치와 리프트를 매 프레임 움직입니다. 목표 집계는 Tick에서 0.25초마다 합니다.
    PrimaryActorTick.TickInterval = 0.0f;
    ExitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ExitMesh"));
    SetRootComponent(ExitMesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) ExitMesh->SetStaticMesh(Cube.Object);
    ExitMesh->SetCollisionProfileName(TEXT("BlockAll"));
    LiftButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LiftButton"));
    LiftButton->SetupAttachment(ExitMesh);
    LiftButton->SetUsingAbsoluteLocation(true);
    LiftButton->SetUsingAbsoluteRotation(true);
    LiftButton->SetUsingAbsoluteScale(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ButtonMesh(TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftButton.SM_Exit_LiftButton"));
    if (ButtonMesh.Succeeded()) LiftButton->SetStaticMesh(ButtonMesh.Object);
    // 상호작용 선(Visibility)에만 걸리게 해서, 버튼을 바라보고 E를 누를 수 있게 합니다.
    LiftButton->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    LiftButton->SetCollisionResponseToAllChannels(ECR_Ignore);
    LiftButton->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    LiftButton->SetVisibility(false);
    Cage.Create(this, ExitMesh);
    Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ExitSign"));
    Sign->SetupAttachment(ExitMesh);
    Sign->SetRelativeLocation(FVector(-51, 0, 65));
    Sign->SetRelativeRotation(FRotator(0, 180, 0));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(24);
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultOpen(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
    if (DefaultOpen.Succeeded()) OpenSound = DefaultOpen.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultHatch(TEXT("/Game/Audio/Interaction/Exit_HatchPress.Exit_HatchPress"));
    if (DefaultHatch.Succeeded()) HatchSound = DefaultHatch.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftMove(TEXT("/Game/Audio/Interaction/Lift_Move.Lift_Move"));
    if (DefaultLiftMove.Succeeded()) LiftMoveSound = DefaultLiftMove.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftArrive(TEXT("/Game/Audio/Interaction/Lift_Arrive.Lift_Arrive"));
    if (DefaultLiftArrive.Succeeded()) LiftArriveSound = DefaultLiftArrive.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultKeycard(TEXT("/Game/Audio/Interaction/Generator_BatteryInsert.Generator_BatteryInsert"));
    if (DefaultKeycard.Succeeded()) KeycardSound = DefaultKeycard.Object;
    OnRep_Objectives();
}

void AExitGateActor::BeginPlay()
{
    Super::BeginPlay();
    FindLift();
    if (GetNetMode() != NM_DedicatedServer) PlaceIndicatorLamps();
    if (HasAuthority()) SpawnKeySlot();
}

const AStaticMeshActor* AExitGateActor::FindControlBox() const
{
    if (const ULevel* Level = GetLevel())
        for (AActor* Actor : Level->Actors)
            if (const AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor))
                if (const UStaticMesh* Asset = Mesh->GetStaticMeshComponent()->GetStaticMesh(); Asset && Asset->GetName() == TEXT("SM_Exit_ControlBox")) return Mesh;
    return nullptr;
}

void AExitGateActor::SpawnKeySlot()
{
    // 제어함 앞면, 발전기 표시등 아래에 카드 슬롯을 붙입니다. 제어함이 없는 시험 맵의 출구는 키카드 없이 열립니다
    const AStaticMeshActor* Box = FindControlBox();
    if (!Box || KeySlot) return;
    FActorSpawnParameters Spawn;
    Spawn.Owner = this;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FTransform Where = FTransform(KeySlotOffset) * Box->GetActorTransform();
    KeySlot = GetWorld()->SpawnActor<AExitKeySlot>(AExitKeySlot::StaticClass(), Where, Spawn);
    if (!KeySlot) return;
    KeySlot->Setup(this);
    bRequiresKeycard = true;
    RefreshObjectives();
}

bool AExitGateActor::InsertKeycard(ADimhallowCharacter* Character)
{
    if (!HasAuthority() || !bRequiresKeycard || bKeycardIn || !IsValid(Character) || !Character->CanPlay()) return false;
    UInventoryComponent* Inventory = Character->GetInventory();
    AKeycardItem* Card = Inventory ? Cast<AKeycardItem>(Inventory->GetEquippedItem()) : nullptr;
    if (!Card || !Inventory->RemoveItem(Card)) return false;
    // 손에서 슬롯으로 바로 옮깁니다. 들고 있던 카드는 없어지고 슬롯에 꽂힌 카드가 보입니다
    Card->Destroy();
    DebugInsertKeycard();
    UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] Keycard in: %s"), *Character->GetName());
    return true;
}

void AExitGateActor::SetRequiresKeycard(bool bRequires)
{
    if (!HasAuthority()) return;
    bRequiresKeycard = bRequires;
    RefreshObjectives();
}

void AExitGateActor::DebugInsertKeycard()
{
    if (!HasAuthority() || bKeycardIn) return;
    bKeycardIn = true;
    if (KeySlot) KeySlot->SetCardIn();
    if (ARoundState* Round = ARoundState::Find(GetWorld())) Round->SetKeycardState(EKeycardState::Inserted);
    MulticastPlayKeycardSound();
    RefreshObjectives();
    ForceNetUpdate();
}

void AExitGateActor::MulticastPlayKeycardSound_Implementation()
{
    if (KeycardSound && GetNetMode() != NM_DedicatedServer)
        UGameplayStatics::PlaySoundAtLocation(this, KeycardSound, KeySlot ? KeySlot->GetActorLocation() : GetActorLocation());
}

void AExitGateActor::FindLift()
{
    // 같은 모듈 안의 해치 두 짝과 리프트를 찾아 움직일 수 있게 합니다. 서버에서도 움직여야 몸이 리프트를 따라 내려갑니다.
    const ULevel* Level = GetLevel();
    const AStaticMeshActor* Pad = nullptr;
    if (Level)
        for (AActor* Actor : Level->Actors)
            if (AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor))
            {
                const UStaticMesh* Asset = Mesh->GetStaticMeshComponent()->GetStaticMesh();
                const FString Name = Asset ? Asset->GetName() : FString();
                if (Name == TEXT("SM_Exit_HatchDoor")) { HatchDoors.Add(Mesh); HatchDoorStarts.Add(Mesh->GetActorTransform()); }
                else if (Name == TEXT("SM_Exit_LiftPlatform")) { LiftActor = Mesh; LiftStart = Mesh->GetActorTransform(); }
                else if (Name == TEXT("SM_Exit_Pad")) Pad = Mesh;
            }
    if (!LiftActor) return;
    // 리프트가 있는 탈출구는 리프트 위 버튼으로 떠납니다. 제어함 자리에 남은 보이지 않는 상자는 조준에 걸려
    // "발전기를 모두 켜야 합니다" 안내가 뜨므로 충돌을 끕니다. 상호작용은 버튼(LiftButton)만 받습니다.
    ExitMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // 발전기 현황 표지판은 제어함 옆이 아니라 해치 위 공중에 띄웁니다. 방향은 보는 사람을 따라 돕니다(UpdateLift).
    Sign->SetUsingAbsoluteLocation(true);
    Sign->SetUsingAbsoluteRotation(true);
    Sign->SetWorldLocation(LiftStart.GetLocation() + FVector(0, 0, SignHeight));
    Sign->SetWorldSize(SignWorldSize);
    for (AActor* Door : HatchDoors) Door->GetRootComponent()->SetMobility(EComponentMobility::Movable);
    LiftActor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
    // 레버 대신 리프트 기둥의 버튼. 바깥쪽 상자에서 리프트를 바라보게 붙어 있습니다.
    LiftButton->SetVisibility(true);
    if (GetNetMode() == NM_DedicatedServer || !Pad) return;
    // 해치 틀 네 모서리의 경고등과 갱도에서 올려 비추는 빛. 문이 열리기 시작하면 켜집니다.
    UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/M_MapGen_Emissive.M_MapGen_Emissive"));
    const FTransform PadTransform = Pad->GetActorTransform();
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FVector Corner((Index & 1) ? 243.0f : -243.0f, (Index & 2) ? 243.0f : -243.0f, 177.0f);
        if (Sphere && Emissive)
        {
            UStaticMeshComponent* Lamp = NewObject<UStaticMeshComponent>(this);
            Lamp->SetStaticMesh(Sphere);
            Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Lamp->SetCastShadow(false);
            Lamp->SetupAttachment(GetRootComponent());
            Lamp->SetUsingAbsoluteLocation(true);
            Lamp->SetUsingAbsoluteRotation(true);
            Lamp->SetUsingAbsoluteScale(true);
            Lamp->RegisterComponent();
            Lamp->SetWorldLocation(PadTransform.TransformPosition(Corner));
            Lamp->SetWorldScale3D(FVector(0.13f));
            UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Emissive, this);
            Material->SetVectorParameterValue(TEXT("Color"), FrameLampColor);
            Material->SetScalarParameterValue(TEXT("Intensity"), 0.3f);
            Lamp->SetMaterial(0, Material);
            FrameLamps.Add(Lamp);
            FrameLampMaterials.Add(Material);
        }
        UPointLightComponent* Glow = NewObject<UPointLightComponent>(this);
        Glow->SetupAttachment(GetRootComponent());
        Glow->SetUsingAbsoluteLocation(true);
        Glow->RegisterComponent();
        Glow->SetWorldLocation(PadTransform.TransformPosition(Corner + FVector(0, 0, 15)));
        Glow->SetIntensityUnits(ELightUnits::Candelas);
        Glow->SetIntensity(FrameLightIntensity);
        Glow->SetAttenuationRadius(700.f);
        Glow->SetLightColor(FrameLampColor);
        Glow->SetCastShadows(false);
        Glow->SetVisibility(false);
        FrameLights.Add(Glow);
        // 깜빡이는 경고등은 빛 괴물이 보는 빛입니다. 괴물은 서버에만 있으므로 방장 컴퓨터의 것이 쓰입니다.
        // (갱도 빛은 광원이 리프트 바닥판 밑에 있어 밖에서 보이지 않으므로 쓰지 않습니다)
        ULightSourceComponent* Source = NewObject<ULightSourceComponent>(this);
        Source->TargetLightName = Glow->GetFName();
        Source->GlowSampleDistance = LampGlowDistance;
        Source->RegisterComponent();
        FrameLightSources.Add(Source);
    }
    ShaftLight = NewObject<USpotLightComponent>(this);
    ShaftLight->SetupAttachment(GetRootComponent());
    ShaftLight->SetUsingAbsoluteLocation(true);
    ShaftLight->SetUsingAbsoluteRotation(true);
    ShaftLight->RegisterComponent();
    ShaftLight->SetWorldLocationAndRotation(PadTransform.TransformPosition(FVector(0, 0, 25)), FRotator(90, 0, 0));
    ShaftLight->SetIntensityUnits(ELightUnits::Candelas);
    ShaftLight->SetIntensity(60.f);
    ShaftLight->SetAttenuationRadius(1500.f);
    ShaftLight->SetOuterConeAngle(50.f);
    ShaftLight->SetInnerConeAngle(30.f);
    ShaftLight->SetLightColor(FLinearColor(1.0f, 0.85f, 0.6f));
    ShaftLight->SetCastShadows(false);
    ShaftLight->SetVisibility(false);
}

double AExitGateActor::GetServerTime() const
{
    const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

float AExitGateActor::GetHatchOpen(double Now) const
{
    if (OpenStartTime < 0.0) return 0.0f;
    // 기계처럼 일정하게, 중간중간 걸리듯 열립니다.
    const float T = FMath::Clamp(static_cast<float>(Now - OpenStartTime - HatchDelay) / HatchOpenTime, 0.0f, 1.0f);
    const float Stutter = FMath::Sin(T * PI * 9.0f) * 0.012f * (1.0f - T);
    return FMath::Clamp(FMath::SmoothStep(0.0f, 1.0f, T) * 0.15f + T * 0.85f + Stutter, 0.0f, 1.0f);
}

float AExitGateActor::GetLiftHeight(double Now) const
{
    if (OpenStartTime < 0.0) return 0.0f;
    // 해치가 80% 열리면 덜컹거리며 올라오고, 출발하면 천천히 내려갑니다.
    const float Rise = FMath::Clamp(static_cast<float>(Now - OpenStartTime - HatchDelay - HatchOpenTime * 0.8f) / LiftRiseTime, 0.0f, 1.0f);
    float Height = LiftTravel * (FMath::SmoothStep(0.0f, 1.0f, Rise) + FMath::Sin(Rise * PI * 6.0f) * 0.02f * (1.0f - Rise));
    if (DepartTime >= 0.0)
    {
        const float Down = FMath::Clamp(static_cast<float>(Now - DepartTime) / LiftDescendTime, 0.0f, 1.0f);
        Height = LiftTravel * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Down));
    }
    return FMath::Clamp(Height, 0.0f, LiftTravel);
}

double AExitGateActor::GetDepartTime(const UWorld* World)
{
    if (World)
        for (TActorIterator<AExitGateActor> It(World); It; ++It)
            if (It->DepartTime >= 0.0) return It->DepartTime;
    return -1.0;
}

bool AExitGateActor::IsOnLift(const ADimhallowCharacter* Character) const
{
    if (!LiftActor || !IsValid(Character)) return false;
    // 리프트 바닥(가로세로 3.96m) 안, 바닥 위 2.5m 안에 서 있으면 탄 것입니다.
    const FVector Local = LiftActor->GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
    return FMath::Abs(Local.X) < 190.0f && FMath::Abs(Local.Y) < 190.0f && Local.Z > -20.0f && Local.Z < 250.0f;
}

bool AExitGateActor::GetTestStandSpot(FVector& OutFloor, FRotator& OutView) const
{
    // 리프트가 다 올라와 있으면 리프트 위 버튼 앞, 아니면 리프트가 열리는 쪽(+X) 해치 바깥에 세웁니다.
    const bool bLiftUp = LiftActor && DepartTime < 0.0 && GetLiftHeight(GetServerTime()) >= LiftTravel - 1.0f;
    const FTransform Base = LiftActor ? (bLiftUp ? LiftActor->GetActorTransform() : LiftStart) : GetActorTransform();
    const FVector Spot = Base.TransformPosition(LiftActor ? FVector(bLiftUp ? 30.0f : 380.0f, 0.0f, 0.0f) : FVector(-250.0f, 0.0f, 0.0f));
    const FVector Target = bLiftUp ? LiftButton->GetComponentLocation() : (LiftActor ? LiftStart.GetLocation() : GetActorLocation());
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ExitTestSpot), false);
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It) Params.AddIgnoredActor(*It);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Spot + FVector(0, 0, 400.0f), Spot - FVector(0, 0, 800.0f), ECC_Visibility, Params)) return false;
    OutFloor = Hit.ImpactPoint;
    // 눈높이(바닥에서 약 1.6m)에서 버튼이나 해치를 바라봅니다.
    OutView = (Target - (OutFloor + FVector(0, 0, 160.0f))).Rotation();
    return true;
}

void AExitGateActor::CountRiders(int32& OutAboard, int32& OutAlive) const
{
    OutAboard = OutAlive = 0;
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
    {
        if (!It->CanPlay() || It->IsActorBeingDestroyed()) continue;
        ++OutAlive;
        if (IsOnLift(*It)) ++OutAboard;
    }
}

void AExitGateActor::UpdateLift()
{
    if (!LiftActor) return;
    const double Now = GetServerTime();
    if (HasAuthority() && bUnlocked && OpenStartTime < 0.0)
    {
        OpenStartTime = Now;
        ForceNetUpdate();
    }
    // 해치 두 짝은 경첩을 축으로 위로 젖혀 열립니다.
    const float Open = GetHatchOpen(Now);
    for (int32 Index = 0; Index < HatchDoors.Num(); ++Index)
        if (HatchDoors[Index])
            HatchDoors[Index]->SetActorRotation((HatchDoorStarts[Index].GetRotation() * FRotator(-90.0f * Open, 0.0f, 0.0f).Quaternion()).Rotator());
    LiftActor->SetActorLocation(LiftStart.GetLocation() + FVector(0, 0, GetLiftHeight(Now)));
    // 버튼은 리프트 기둥 상자 앞에 붙어 리프트와 같이 움직이고, 누르면 쑥 들어갔다 나옵니다.
    const float Press = ButtonPressedAt >= 0.0 && Now - ButtonPressedAt < 0.35 ? 1.5f : 0.0f;
    const FTransform Lift = LiftActor->GetActorTransform();
    LiftButton->SetWorldLocationAndRotation(Lift.TransformPosition(FVector(-176.0f - Press, 0.0f, 110.0f)), Lift.GetRotation());
    // 내려가기 시작하면 탄 사람은 리프트에서 내리거나 뛰어내리지 못합니다.
    Cage.Update(Lift, DepartTime >= 0.0);
    UpdateAlarm(Now);
    if (GetNetMode() == NM_DedicatedServer) return;
    // 해치 위 표지판이 이 컴퓨터의 카메라 쪽을 보게 돌립니다(글자는 앞면에서만 보이므로).
    if (const APlayerController* Viewer = GetWorld()->GetFirstPlayerController(); Viewer && Viewer->PlayerCameraManager)
    {
        const FVector ToCamera = Viewer->PlayerCameraManager->GetCameraLocation() - Sign->GetComponentLocation();
        Sign->SetWorldRotation(FRotator(0.0f, ToCamera.Rotation().Yaw, 0.0f));
    }
    // 문이 열리기 시작하면 틀의 경고등이 깜빡이며 켜지고, 갱도에서 빛이 올라옵니다.
    const bool bLit = OpenStartTime >= 0.0;
    const float Blink = bLit ? 0.55f + 0.45f * FMath::Abs(FMath::Sin(static_cast<float>(Now - OpenStartTime) * 3.0f)) : 0.0f;
    for (int32 Index = 0; Index < FrameLampMaterials.Num(); ++Index)
        FrameLampMaterials[Index]->SetScalarParameterValue(TEXT("Intensity"), bLit ? 20.0f * Blink : 0.3f);
    for (UPointLightComponent* Glow : FrameLights)
    {
        Glow->SetVisibility(bLit);
        Glow->SetIntensity(FrameLightIntensity * Blink);
    }
    if (ShaftLight) ShaftLight->SetVisibility(bLit && Open > 0.05f);
    // 리프트가 출발하면 탄 사람의 화면이 천천히 까매집니다.
    if (DepartTime >= 0.0 && !bFadedOut)
    {
        const APlayerController* PC = GetWorld()->GetFirstPlayerController();
        const ADimhallowCharacter* Me = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
        if (Me && Me->CanPlay() && PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, DepartFadeTime, FLinearColor::Black, false, true);
            bFadedOut = true;
        }
    }
}

void AExitGateActor::UpdateAlarm(double Now)
{
    // 해치가 열리기 시작하면 사이렌이 울리고, 해치가 젖혀지는 동안 큰 기계 프레스가 돌다가 다 열리는 순간 쾅 하고 멈춥니다.
    const double Since = OpenStartTime >= 0.0 ? Now - OpenStartTime : -1.0;
    const bool bSiren = Since >= 0.0 && Since < SirenDuration && DepartTime < 0.0;
    const bool bHatch = Since >= HatchDelay && Since < HatchDelay + HatchOpenTime;
    // 서버: 울리는 동안 주기적으로 괴물에게 알려서, 근처 소리 괴물이 몰려오게 합니다.
    if (HasAuthority() && (bSiren || bHatch) && SirenNoiseRadius > 0.0f && Now - LastAlarmNoiseTime >= SirenNoiseInterval)
    {
        LastAlarmNoiseTime = Now;
        if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
            Sounds->ReportSound(LiftStart.GetLocation() + FVector(0, 0, 150), SirenNoiseRadius, this);
    }
    if (GetNetMode() == NM_DedicatedServer) return;
    auto Drive = [this](TObjectPtr<UAudioComponent>& Audio, bool bOn, UClass* SoundClass, float Volume)
    {
        if (bOn && !Audio)
        {
            Audio = NewObject<UAudioComponent>(this);
            Audio->SetupAttachment(GetRootComponent());
            Audio->SetUsingAbsoluteLocation(true);
            Audio->bAutoActivate = false;
            Audio->bOverrideAttenuation = true;
            Audio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(SirenSoundRadius);
            Audio->RegisterComponent();
            Audio->SetWorldLocation(LiftStart.GetLocation() + FVector(0, 0, 150));
            Audio->SetSound(NewObject<USoundBase>(this, SoundClass));
            Audio->SetVolumeMultiplier(Volume);
            Audio->Play();
        }
        else if (!bOn && Audio)
        {
            Audio->Stop();
            Audio->DestroyComponent();
            Audio = nullptr;
        }
    };
    Drive(SirenAudio, bSiren, UExitSirenSound::StaticClass(), SirenVolume);
    UpdateHatchSound(Since);
    UpdateLiftSounds(Now, Since);
}

void AExitGateActor::UpdateHatchSound(double Since)
{
    if (Since < 0.0)
    {
        bHatchSoundPlayed = false;
        return;
    }
    if (bHatchSoundPlayed || !HatchSound) return;
    // 소리 안에서 문이 다 열리는 지점(마지막 쾅)이 해치가 다 열리는 순간에 오게 맞춥니다.
    // 해치가 여는 시간보다 그 지점이 늦으면 앞부분을 건너뛰고, 이르면 그만큼 늦게 틉니다.
    const double PlayAt = HatchDelay + FMath::Max(0.0f, HatchOpenTime - HatchSoundOpenedAt);
    if (Since < PlayAt) return;
    bHatchSoundPlayed = true;
    // 늦게 들어와 이미 한참 지났으면 틀지 않습니다
    if (Since > PlayAt + 0.5) return;
    USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
    Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SirenSoundRadius);
    const float StartAt = FMath::Max(0.0f, HatchSoundOpenedAt - HatchOpenTime) + static_cast<float>(Since - PlayAt);
    UGameplayStatics::SpawnSoundAtLocation(this, HatchSound, LiftStart.GetLocation() + FVector(0, 0, 150), FRotator::ZeroRotator,
        HatchSoundVolume, 1.0f, StartAt, Attenuation);
}

void AExitGateActor::UpdateLiftSounds(double Now, double Since)
{
    if (!LiftActor || Since < 0.0)
    {
        LiftRiseSound.Reset();
        LiftDescendSound.Reset();
        return;
    }
    FLiftRideSound::FSettings Settings;
    Settings.Move = LiftMoveSound;
    Settings.Arrive = LiftArriveSound;
    Settings.ArriveLead = LiftArriveLead;
    Settings.Radius = LiftSoundRadius;
    Settings.Volume = LiftSoundVolume;
    USceneComponent* Platform = LiftActor->GetRootComponent();
    if (DepartTime < 0.0)
    {
        // 해치가 80% 열리면 올라오기 시작해서 LiftRiseTime 뒤에 멈춥니다(GetLiftHeight와 같은 시각)
        const double RiseStart = HatchDelay + HatchOpenTime * 0.8;
        LiftRiseSound.Update(this, Platform, static_cast<float>(Since - RiseStart), LiftRiseTime, Settings);
        return;
    }
    // 출발하면 올라올 때 소리는 끊고 내려가는 소리를 처음부터 틉니다. 다 내려가기 전에 화면이 어두워지고 맵을 떠나므로 멈추는 소리는 없습니다
    LiftRiseSound.Reset();
    Settings.Arrive = nullptr;
    LiftDescendSound.Update(this, Platform, static_cast<float>(Now - DepartTime), LiftDescendTime, Settings);
}

void AExitGateActor::FinishDeparture()
{
    if (!HasAuthority()) return;
    // 버튼을 누른 순간 살아 있는 사람은 전부 타 있었고 그 뒤로는 아무도 되살아나지 못하므로, 지금 서 있는 사람은 모두 탈출합니다.
    // 내려가는 사이에 리프트 밖으로 뛰어내린 사람도 함께 내보내야 혼자 남아 판이 안 끝나는 일이 없습니다.
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
        if (It->CanPlay() && !It->IsActorBeingDestroyed()) It->EscapeOnServer();
    RefreshObjectives();
    ForceNetUpdate();
}

void AExitGateActor::PlaceIndicatorLamps()
{
    // 탈출구 모듈의 제어함(SM_Exit_ControlBox) 정면에 있는 표시등 세 개 위에 발광 덮개를 씌웁니다. 제어함 정면은 +X이고,
    // 표시등은 높이 152cm에 좌우 -20, 0, 20cm에 있습니다.
    const ULevel* Level = GetLevel();
    const AStaticMeshActor* Box = nullptr;
    if (Level)
        for (AActor* Actor : Level->Actors)
            if (const AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor))
                if (const UStaticMesh* Asset = Mesh->GetStaticMeshComponent()->GetStaticMesh(); Asset && Asset->GetName() == TEXT("SM_Exit_ControlBox")) { Box = Mesh; break; }
    if (!Box) return;
    UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/M_MapGen_Emissive.M_MapGen_Emissive"));
    if (!Sphere || !Emissive) return;
    const FTransform BoxTransform = Box->GetActorTransform();
    const float LampY[] = { -20.0f, 0.0f, 20.0f };
    for (int32 Index = 0; Index < 3; ++Index)
    {
        UStaticMeshComponent* Lamp = NewObject<UStaticMeshComponent>(this);
        Lamp->SetStaticMesh(Sphere);
        Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Lamp->SetCastShadow(false);
        Lamp->SetupAttachment(GetRootComponent());
        Lamp->SetUsingAbsoluteLocation(true);
        Lamp->SetUsingAbsoluteRotation(true);
        Lamp->SetUsingAbsoluteScale(true);
        Lamp->RegisterComponent();
        Lamp->SetWorldLocationAndRotation(BoxTransform.TransformPosition(FVector(21.0f, LampY[Index], 152.0f)), BoxTransform.GetRotation());
        Lamp->SetWorldScale3D(FVector(0.06f, 0.1f, 0.1f));
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Emissive, this);
        Lamp->SetMaterial(0, Material);
        IndicatorLamps.Add(Lamp);
        IndicatorMaterials.Add(Material);
        if (IndicatorLightIntensity <= 0.0f) continue;
        UPointLightComponent* Glow = NewObject<UPointLightComponent>(this);
        Glow->SetupAttachment(GetRootComponent());
        Glow->SetUsingAbsoluteLocation(true);
        Glow->RegisterComponent();
        Glow->SetWorldLocation(BoxTransform.TransformPosition(FVector(30.0f, LampY[Index], 152.0f)));
        Glow->SetIntensityUnits(ELightUnits::Candelas);
        Glow->SetIntensity(IndicatorLightIntensity);
        Glow->SetAttenuationRadius(140.f);
        Glow->SetLightColor(IndicatorOnColor);
        Glow->SetCastShadows(false);
        IndicatorLights.Add(Glow);
    }
    RefreshIndicatorLamps();
}

void AExitGateActor::RefreshIndicatorLamps()
{
    for (int32 Index = 0; Index < IndicatorMaterials.Num(); ++Index)
    {
        const bool bLit = Index < PoweredCount;
        IndicatorMaterials[Index]->SetVectorParameterValue(TEXT("Color"), bLit ? IndicatorOnColor : IndicatorOffColor);
        IndicatorMaterials[Index]->SetScalarParameterValue(TEXT("Intensity"), bLit ? 25.0f : 0.6f);
        if (IndicatorLights.IsValidIndex(Index)) IndicatorLights[Index]->SetVisibility(bLit);
    }
}

void AExitGateActor::RefreshObjectives()
{
    if (!HasAuthority()) return;
    int32 Powered = 0, Required = 0;
    for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
    {
        if (It->IsActorBeingDestroyed()) continue;
        ++Required;
        if (It->IsPowered()) ++Powered;
    }
    PoweredCount = Powered;
    RequiredCount = Required;
    // 발전기가 없는 맵이 실수로 즉시 클리어되는 것을 방지합니다.
    const bool bWasUnlocked = bUnlocked;
    // 발전기를 모두 켜고, 키카드가 필요한 출구면 키카드까지 꽂아야 열립니다
    bUnlocked = Required > 0 && Powered == Required && (!bRequiresKeycard || bKeycardIn);
    if (bUnlocked && !bWasUnlocked)
        UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] Exit unlocked: %d/%d"), Powered, Required);
    const bool bWasEveryoneEscaped = IsEveryoneEscaped();
    const bool bWasTeamWiped = IsTeamWiped();
    TotalPlayers = EscapedPlayers = DownedPlayers = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        const ADimhallowCharacter* Player = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
        if (!IsValid(Player) || Player->IsActorBeingDestroyed()) continue;
        ++TotalPlayers;
        if (Player->HasEscaped()) ++EscapedPlayers;
        if (Player->IsDowned()) ++DownedPlayers;
    }
    if (IsEveryoneEscaped() && !bWasEveryoneEscaped)
        UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] All remaining players escaped: %d"), EscapedPlayers);
    if (IsTeamWiped() && !bWasTeamWiped)
        UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] All players downed: %d"), DownedPlayers);
    OnRep_Objectives();
}

bool AExitGateActor::TryEscape(ADimhallowCharacter* Character)
{
    if (!HasAuthority() || !IsValid(Character) || !Character->CanPlay() || Character->IsActorBeingDestroyed()) return false;
    RefreshObjectives(); // RPC 도착 시점의 서버 상태로 재검사합니다.
    if (!bUnlocked) return false;
    if (LiftActor)
    {
        // 리프트가 다 올라와 있고, 버튼을 누른 사람이 리프트 위에서 버튼을 보고 있고, 살아 있는 사람이 전부 타 있어야 출발합니다.
        const double Now = GetServerTime();
        if (DepartTime >= 0.0 || GetLiftHeight(Now) < LiftTravel - 1.0f || !IsOnLift(Character)) return false;
        const APlayerController* PC = Cast<APlayerController>(Character->GetController());
        if (!PC || PC->GetPawn() != Character || PC->IsLookInputIgnored()) return false;
        const FVector Eye = Character->GetPawnViewLocation();
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(LiftButton), false, Character);
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, LiftButton->GetComponentLocation(), ECC_Visibility, Params)
            || Hit.GetComponent() != LiftButton || FVector::Distance(Eye, Hit.ImpactPoint) > 250.f) return false;
        ButtonPressedAt = Now;
        int32 Aboard = 0, Alive = 0;
        CountRiders(Aboard, Alive);
        if (Aboard < Alive)
        {
            UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] Lift waits: %d/%d aboard"), Aboard, Alive);
            ForceNetUpdate();
            return false;
        }
        DepartTime = Now;
        GetWorldTimerManager().SetTimer(DepartTimer, this, &AExitGateActor::FinishDeparture, DepartFadeTime + 0.3f, false);
        UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] Lift departs with %d riders"), Aboard);
        ForceNetUpdate();
        return true;
    }
    const APlayerController* PC = Cast<APlayerController>(Character->GetController());
    if (!PC || PC->GetPawn() != Character || PC->IsLookInputIgnored()) return false;
    const FVector Eye = Character->GetPawnViewLocation();
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(EscapeRange), false, Character);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, GetActorLocation(), ECC_Visibility, Params)
        || Hit.GetActor() != this || FVector::Distance(Eye, Hit.ImpactPoint) > 250.f) return false;
    Character->EscapeOnServer();
    RefreshObjectives();
    ForceNetUpdate();
    return Character->HasEscaped();
}

void AExitGateActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // 목표 집계는 0.25초마다, 해치와 리프트는 매 프레임 움직입니다.
    RefreshTimer += DeltaSeconds;
    if (HasAuthority() && RefreshTimer >= 0.25f)
    {
        RefreshTimer = 0.0f;
        RefreshObjectives();
    }
    UpdateLift();
}
FText AExitGateActor::GetInteractionText_Implementation() const
{
    if (LiftActor)
    {
        // 리프트 버튼의 안내: 아직 안 올라왔으면 기다리라고, 전원이 안 탔으면 몇 명 탔는지 알려 줍니다.
        if (!bUnlocked && PoweredCount < RequiredCount) return FText::FromString(FString::Printf(TEXT("발전기를 모두 켜야 합니다 (%d/%d)"), PoweredCount, RequiredCount));
        if (!bUnlocked) return FText::FromString(TEXT("제어함에 탈출구 키카드를 꽂아야 합니다"));
        if (DepartTime >= 0.0) return FText::GetEmpty();
        if (GetLiftHeight(GetServerTime()) < LiftTravel - 1.0f) return FText::FromString(TEXT("리프트가 올라오는 중"));
        int32 Aboard = 0, Alive = 0;
        CountRiders(Aboard, Alive);
        return FText::FromString(Aboard < Alive ? FString::Printf(TEXT("모두 탑승해야 출발합니다 (%d/%d)"), Aboard, Alive)
            : FString::Printf(TEXT("리프트 출발 (%d/%d 탑승)"), Aboard, Alive));
    }
    return FText::FromString(bUnlocked ? TEXT("출구로 탈출") : FString::Printf(TEXT("출구 잠김 (발전기 %d/%d)"), PoweredCount, RequiredCount));
}
void AExitGateActor::OnRep_Objectives()
{
    // 엔진 기본 폰트로도 보이도록 월드 표지판은 영문, HUD 안내는 한국어입니다.
    // 리프트가 있는 탈출구는 리프트 위 버튼으로 떠나므로 그렇게 안내합니다.
    const TCHAR* OpenText = LiftActor ? TEXT("EXIT - OPEN\nRIDE THE LIFT") : TEXT("EXIT - OPEN\n[E] ESCAPE");
    FString LockedText = FString::Printf(TEXT("EXIT - LOCKED\nGENERATORS %d / %d"), PoweredCount, RequiredCount);
    if (bRequiresKeycard) LockedText += bKeycardIn ? TEXT("\nKEYCARD OK") : TEXT("\nKEYCARD NEEDED");
    Sign->SetText(FText::FromString(bUnlocked ? FString(OpenText) : LockedText));
    Sign->SetTextRenderColor(bUnlocked ? FColor::Green : FColor::Red);
    RefreshIndicatorLamps();
    // 시작 전에 받은 상태(나중에 들어온 플레이어)는 소리 없이 기록만 합니다.
    const bool bJustOpened = bUnlocked && !bShownUnlocked;
    bShownUnlocked = bUnlocked;
    if (bJustOpened && OpenSound && HasActorBegunPlay() && GetNetMode() != NM_DedicatedServer)
    {
        USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
        Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(OpenSoundRadius);
        UGameplayStatics::SpawnSoundAtLocation(this, OpenSound, GetActorLocation(), FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
    }
}
void AExitGateActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AExitGateActor, bUnlocked);
    DOREPLIFETIME(AExitGateActor, PoweredCount);
    DOREPLIFETIME(AExitGateActor, RequiredCount);
    DOREPLIFETIME(AExitGateActor, EscapedPlayers);
    DOREPLIFETIME(AExitGateActor, TotalPlayers);
    DOREPLIFETIME(AExitGateActor, DownedPlayers);
    DOREPLIFETIME(AExitGateActor, OpenStartTime);
    DOREPLIFETIME(AExitGateActor, DepartTime);
    DOREPLIFETIME(AExitGateActor, bRequiresKeycard);
    DOREPLIFETIME(AExitGateActor, bKeycardIn);
}
