#include "ExitGateActor.h"
#include "GeneratorActor.h"
#include "gogamesoCharacter.h"
#include "gogameso.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

AExitGateActor::AExitGateActor()
{
    bReplicates = true;
    bAlwaysRelevant = true; // 멀리 있는 플레이어와 탈출한 플레이어도 전체 결과를 받습니다.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.25f;
    ExitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ExitMesh"));
    SetRootComponent(ExitMesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) ExitMesh->SetStaticMesh(Cube.Object);
    ExitMesh->SetCollisionProfileName(TEXT("BlockAll"));
    Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ExitSign"));
    Sign->SetupAttachment(ExitMesh);
    Sign->SetRelativeLocation(FVector(-51, 0, 65));
    Sign->SetRelativeRotation(FRotator(0, 180, 0));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(24);
    static ConstructorHelpers::FObjectFinder<USoundBase> DefaultOpen(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
    if (DefaultOpen.Succeeded()) OpenSound = DefaultOpen.Object;
    OnRep_Objectives();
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
    bUnlocked = Required > 0 && Powered == Required;
    if (bUnlocked && !bWasUnlocked)
        UE_LOG(Loggogameso, Log, TEXT("[Escape][Server] Exit unlocked: %d/%d"), Powered, Required);
    const bool bWasEveryoneEscaped = IsEveryoneEscaped();
    const bool bWasTeamWiped = IsTeamWiped();
    TotalPlayers = EscapedPlayers = DownedPlayers = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        const AgogamesoCharacter* Player = PC ? Cast<AgogamesoCharacter>(PC->GetPawn()) : nullptr;
        if (!IsValid(Player) || Player->IsActorBeingDestroyed()) continue;
        ++TotalPlayers;
        if (Player->HasEscaped()) ++EscapedPlayers;
        if (Player->IsDowned()) ++DownedPlayers;
    }
    if (IsEveryoneEscaped() && !bWasEveryoneEscaped)
        UE_LOG(Loggogameso, Log, TEXT("[Escape][Server] All remaining players escaped: %d"), EscapedPlayers);
    if (IsTeamWiped() && !bWasTeamWiped)
        UE_LOG(Loggogameso, Log, TEXT("[Escape][Server] All players downed: %d"), DownedPlayers);
    OnRep_Objectives();
}

bool AExitGateActor::TryEscape(AgogamesoCharacter* Character)
{
    if (!HasAuthority() || !IsValid(Character) || !Character->CanPlay() || Character->IsActorBeingDestroyed()) return false;
    RefreshObjectives(); // RPC 도착 시점의 서버 상태로 재검사합니다.
    if (!bUnlocked) return false;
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
    RefreshObjectives();
}
FText AExitGateActor::GetInteractionText_Implementation() const
{
    return FText::FromString(bUnlocked ? TEXT("출구로 탈출") : FString::Printf(TEXT("출구 잠김 (발전기 %d/%d)"), PoweredCount, RequiredCount));
}
void AExitGateActor::OnRep_Objectives()
{
    // 엔진 기본 폰트로도 보이도록 월드 표지판은 영문, HUD 안내는 한국어입니다.
    Sign->SetText(FText::FromString(bUnlocked ? TEXT("EXIT - OPEN\n[E] ESCAPE") : FString::Printf(TEXT("EXIT - LOCKED\n%d / %d"), PoweredCount, RequiredCount)));
    Sign->SetTextRenderColor(bUnlocked ? FColor::Green : FColor::Red);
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
}
