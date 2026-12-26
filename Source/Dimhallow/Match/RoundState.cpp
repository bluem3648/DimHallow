#include "RoundState.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "DimhallowPlayerController.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "Shop/RoomBank.h"
#include "MapGen/StartLiftActor.h"
#include "Items/KeycardItem.h"
#include "Interaction/KeycardDispenserActor.h"
#include "Dimhallow.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/PlayerCameraManager.h"

ARoundState::ARoundState()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.2f;
    static ConstructorHelpers::FObjectFinder<USoundBase> Bell(TEXT("/Game/Audio/UI/Commission_Bell.Commission_Bell"));
    if (Bell.Succeeded()) CommissionSound = Bell.Object;
}
void ARoundState::MulticastCommissionBell_Implementation()
{
    if (CommissionSound && GetNetMode() != NM_DedicatedServer) UGameplayStatics::PlaySound2D(this, CommissionSound, 0.8f);
}
ARoundState* ARoundState::Find(const UWorld* World)
{
    if (!World) return nullptr;
    // 괴물과 캐릭터가 매 프레임 물어보므로, 한 번 찾은 것은 기억해 두고 다시 훑지 않습니다. 에디터에서는 월드가 여럿일 수 있어 월드마다 기억합니다.
    static TArray<TWeakObjectPtr<ARoundState>> Known;
    for (int32 Index = Known.Num() - 1; Index >= 0; --Index)
    {
        ARoundState* Round = Known[Index].Get();
        if (!Round || Round->IsActorBeingDestroyed()) Known.RemoveAtSwap(Index);
        else if (Round->GetWorld() == World) return Round;
    }
    for (TActorIterator<ARoundState> It(World); It; ++It)
    {
        Known.Add(*It);
        return *It;
    }
    return nullptr;
}
void ARoundState::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority()) return;
    // 할당량은 여러 판에 걸쳐 모읍니다. 앞 판들에서 쌓은 만큼에서 시작합니다
    const ARoomBank* Bank = ARoomBank::Get(this);
    Quota = Bank ? Bank->GetQuota() : FShopRules::GetQuota(0);
    QuotaProgress = Bank ? FMath::Min(Bank->GetQuotaBanked(), Quota) : 0;
    bQuotaFilledBefore = Quota > 0 && QuotaProgress >= Quota;
    QuotaRound = Bank ? Bank->GetQuotaRoundsPlayed() + 1 : 1;
    UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Quota %d/%d, round %d of %d, keycard at %d this round"), QuotaProgress, Quota,
        QuotaRound, UShopSettings::Get()->QuotaRounds, GetKeycardTarget());
}
void ARoundState::StartKeycard()
{
    // 앞 판에서 할당량을 다 채웠으면 남은 판은 언제든 나갈 수 있게 시작부터 키카드를 내줍니다
    if (HasAuthority() && bQuotaFilledBefore) DeliverKeycard();
}
int32 ARoundState::GetKeycardTarget() const { return FShopRules::GetKeycardTarget(Quota); }
bool ARoundState::WouldLeavingWipeRoom() const { return !IsQuotaMet() && QuotaRound >= UShopSettings::Get()->QuotaRounds; }
int32 ARoundState::GetKeycardMoneyLeft() const
{
    // 마지막 몇 푼만 남은 판에서는 할당량을 다 채우면 5분의 1이 안 돼도 나갈 수 있습니다
    return IsQuotaMet() ? 0 : FMath::Max(0, GetKeycardTarget() - EarnedPaid);
}
void ARoundState::AddQuotaProgress(int32 Amount)
{
    if (!HasAuthority() || Outcome != ERoundOutcome::Playing || Amount <= 0) return;
    const bool bHadEnough = GetKeycardMoneyLeft() <= 0;
    // 번 돈은 전부 바로 방 돈에 들어가고, 같은 금액이 할당량에도 쌓입니다(탈출해야 할당량에 남음)
    FShopRules::CountTowardsQuota(Amount, Quota, QuotaProgress);
    if (ARoomBank* Bank = ARoomBank::Get(this))
    {
        Bank->AddMoney(Amount);
        EarnedPaid += Amount;
    }
    ForceNetUpdate();
    UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] +%d to the room: quota %d/%d"), Amount, QuotaProgress, Quota);
    // 이번 판에 할당량의 일부(KeycardShare)만 벌어도 키카드가 나옵니다. 그때부터 나갈지 더 벌지는 팀이 정합니다
    if (!bHadEnough && GetKeycardMoneyLeft() <= 0) DeliverKeycard();
}
void ARoundState::StartSubMissions()
{
    if (!HasAuthority() || OfferedSubMissions.Num() > 0) return;
    // 목록에서 겹치지 않게 무작위로 몇 개 골라 의뢰 단말기에 올립니다. 이 맵에서 할 수 없는 의뢰는 건너뜁니다
    TArray<UClass*> Pool;
    for (const TSoftClassPtr<USubMission>& Soft : UShopSettings::Get()->SubMissions)
        if (UClass* Class = Soft.LoadSynchronous(); Class && !Class->HasAnyClassFlags(CLASS_Abstract)) Pool.AddUnique(Class);
    const int32 Wanted = UShopSettings::Get()->SubMissionOffers;
    while (Pool.Num() > 0 && OfferedSubMissions.Num() < Wanted)
    {
        UClass* Class = Pool[FMath::RandRange(0, Pool.Num() - 1)];
        Pool.Remove(Class);
        USubMission* Mission = NewObject<USubMission>(this, Class);
        Mission->Setup(this, OfferedSubMissions.Num());
        if (!Mission->PrepareOffer())
        {
            UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Skipped %s: nothing for it on this map"), *Class->GetName());
            continue;
        }
        OfferedSubMissions.Add(Mission);
        SubMissions.Add(Mission->MakeStatus());
        UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Offered %s (%s, reward %d)"), *Class->GetName(), *Mission->Title, Mission->Reward);
    }
    ForceNetUpdate();
}
bool ARoundState::AcceptSubMission(int32 Index)
{
    if (!HasAuthority() || Outcome != ERoundOutcome::Playing || ActiveSubMission != INDEX_NONE) return false;
    if (!OfferedSubMissions.IsValidIndex(Index) || !OfferedSubMissions[Index] || OfferedSubMissions[Index]->GetState() != ESubMissionState::Offered) return false;
    ActiveSubMission = Index;
    UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Took %s"), *OfferedSubMissions[Index]->GetClass()->GetName());
    // 수주하자마자 끝날 수도 있으므로(Begin에서 완료) 진행 칸은 OnSubMissionChanged가 비웁니다
    OfferedSubMissions[Index]->Accept();
    ForceNetUpdate();
    return true;
}
bool ARoundState::AbandonSubMission()
{
    if (!HasAuthority() || !OfferedSubMissions.IsValidIndex(ActiveSubMission) || !OfferedSubMissions[ActiveSubMission]) return false;
    UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Gave up %s"), *OfferedSubMissions[ActiveSubMission]->GetClass()->GetName());
    OfferedSubMissions[ActiveSubMission]->Abandon();
    return true;
}
void ARoundState::SetGeneratorsOnMap(bool bShow)
{
    if (!HasAuthority() || bGeneratorsOnMap == bShow) return;
    bGeneratorsOnMap = bShow;
    ForceNetUpdate();
}
void ARoundState::SetLandfillOnMap(bool bShow)
{
    if (!HasAuthority() || bLandfillOnMap == bShow) return;
    bLandfillOnMap = bShow;
    ForceNetUpdate();
}
void ARoundState::SetAltarOnMap(bool bShow)
{
    if (!HasAuthority() || bAltarOnMap == bShow) return;
    bAltarOnMap = bShow;
    ForceNetUpdate();
}
void ARoundState::SetSoundNestOnMap(bool bShow)
{
    if (!HasAuthority() || bSoundNestOnMap == bShow) return;
    bSoundNestOnMap = bShow;
    ForceNetUpdate();
}
TArray<AItemBase*> ARoundState::DeliverItems(TSubclassOf<AItemBase> Class, int32 Count)
{
    TArray<AItemBase*> Laid;
    if (!HasAuthority() || !Class || Count <= 0) return Laid;
    // 쉘터의 시작 리프트가 혼자 내려갔다가 싣고 올라옵니다
    for (TActorIterator<AStartLiftActor> It(GetWorld()); It; ++It)
        if (It->RequestDelivery(Class, Count)) return Laid;
    // 리프트가 없는 맵(시험 맵): 살아 있는 첫 사람 앞에 둡니다
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsOutOfPlay()) continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        for (int32 I = 0; I < Count; ++I)
            if (AItemBase* Item = GetWorld()->SpawnActor<AItemBase>(Class, It->GetActorTransform(), Params)) Laid.Add(Item);
        FShopRules::LayOutItemsInFront(GetWorld(), It->GetActorTransform(), Laid);
        break;
    }
    UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] %d %s laid by a player (no start lift)"), Laid.Num(), *Class->GetName());
    return Laid;
}
void ARoundState::NotifySubMissions(FName Event, AActor* Source, int32 Amount)
{
    if (!HasAuthority() || Outcome != ERoundOutcome::Playing || !OfferedSubMissions.IsValidIndex(ActiveSubMission)) return;
    // 수주한 의뢰 하나만 셉니다
    if (USubMission* Mission = OfferedSubMissions[ActiveSubMission]; Mission && Mission->IsActive()) Mission->OnEvent(Event, Source, Amount);
}
void ARoundState::OnSubMissionChanged(int32 Index, const FSubMissionStatus& Status)
{
    if (!SubMissions.IsValidIndex(Index)) return;
    // 의뢰를 받거나 끝냈을 때만 종이 울립니다. 진행 수만 바뀌거나 포기할 때는 조용합니다
    const bool bRing = SubMissions[Index].State != Status.State && (Status.State == ESubMissionState::Active || Status.State == ESubMissionState::Done);
    SubMissions[Index] = Status;
    if (bRing) MulticastCommissionBell();
    // 끝났거나 포기한 의뢰는 진행 칸을 비워 다음 의뢰를 받을 수 있게 합니다
    if (Index == ActiveSubMission && Status.State != ESubMissionState::Active) ActiveSubMission = INDEX_NONE;
    ForceNetUpdate();
}
void ARoundState::SetKeycardState(EKeycardState State)
{
    if (!HasAuthority() || KeycardState == State) return;
    KeycardState = State;
    ForceNetUpdate();
    UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Keycard: %s"), *UEnum::GetValueAsString(State));
}
void ARoundState::RevealExitOnMap()
{
    // 한 번 보이면 판이 끝날 때까지 팀 모두의 지도에 남습니다(카드를 떨어뜨리거나 꽂아도)
    if (!HasAuthority() || bExitOnMap) return;
    bExitOnMap = true;
    ForceNetUpdate();
    UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Keycard picked up: the exit shows on the map"));
}
void ARoundState::DeliverKeycard()
{
    if (KeycardState != EKeycardState::Waiting) return;
    // 쉘터의 키카드 발권기에서 버튼을 누르면 뽑혀 나옵니다
    if (TActorIterator<AKeycardDispenserActor>(GetWorld()))
    {
        SetKeycardState(EKeycardState::Ready);
        return;
    }
    // 리프트가 없는 맵(시험 맵): 살아 있는 첫 사람 발밑에 둡니다
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsOutOfPlay()) continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (AKeycardItem* Card = GetWorld()->SpawnActor<AKeycardItem>(AKeycardItem::StaticClass(), It->GetActorTransform(), Params))
            FShopRules::LayOutItemsInFront(GetWorld(), It->GetActorTransform(), { Card });
        SetKeycardState(EKeycardState::Delivered);
        return;
    }
}
float ARoundState::GetElapsedSeconds() const
{
    if (RoundStartServerTime < 0.0) return 0.0f;
    const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    return float(FMath::Max(0.0, Now - RoundStartServerTime));
}
void ARoundState::AddSoldValue(int32 Amount)
{
    if (!HasAuthority() || Outcome != ERoundOutcome::Playing || Amount <= 0) return;
    SoldValue += Amount;
    ++SoldCount;
    ForceNetUpdate();
}
bool ARoundState::IsPlaying(const UWorld* World)
{
    const auto* Round = Find(World);
    return !Round || Round->Outcome == ERoundOutcome::Playing;
}
bool ARoundState::AreAllPlayersLoaded(const UWorld* World)
{
    const auto* Round = Find(World);
    return Round && Round->bAllPlayersLoaded;
}
void ARoundState::UpdatePlayersLoaded()
{
    if (bAllPlayersLoaded) return;
    auto* Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
    // 아직 맵에 도착하지 않은 인원 + 도착한 인원이 이번 판의 전체 인원입니다.
    int32 Arrived = 0, Loaded = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (const auto* PC = Cast<ADimhallowPlayerController>(It->Get()))
        {
            ++Arrived;
            if (PC->IsLoadingReady()) ++Loaded;
        }
    LoadedPlayers = Loaded;
    ExpectedPlayers = Arrived + (Sessions ? Sessions->GetAwaitingPlayerCount() : 0);
    const bool bAllReady = ExpectedPlayers > 0 && Loaded == ExpectedPlayers;
    // 응답이 없는 플레이어 때문에 모두의 로딩 화면이 멈추지 않게 합니다.
    const bool bTimedOut = StartupSeconds >= GetDefault<ULoadingScreenSettings>()->MaxPlayerWait;
    if (!bAllReady && !bTimedOut) return;
    bAllPlayersLoaded = true;
    RoundStartTime = GetWorld()->GetTimeSeconds();
    {
        const AGameStateBase* GameState = GetWorld()->GetGameState();
        RoundStartServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : RoundStartTime;
    }
    LoadedPlayers = ExpectedPlayers;
    StartSubMissions();
    StartKeycard();
    ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("[Loading][Server] All players loaded after %.1f s%s"), StartupSeconds, bAllReady ? TEXT("") : TEXT(" (gave up waiting)"));
}
void ARoundState::Evaluate()
{
    if (!HasAuthority() || Outcome != ERoundOutcome::Playing) return;
    int32 Active = 0;
    PlayerCount = EscapedCount = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const auto* PC = It->Get();
        const auto* Player = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
        if (!IsValid(Player) || Player->IsActorBeingDestroyed()) continue;
        ++PlayerCount;
        if (Player->HasEscaped()) ++EscapedCount;
        // 구급상자를 가진 사람은 기절해도 스스로 일어날 수 있으므로 아직 끝난 것으로 치지 않습니다. 죽거나 포기하면 끝납니다
        else if (!Player->IsDowned() || Player->MayGetUpAlone()) ++Active;
    }
    if (PlayerCount == 0) return;
    // 남은 사람이 모두 탈출하거나 쓰러졌을 때 결과를 냅니다. 한 명이라도 탈출했으면 승리입니다.
    if (Active == 0) Outcome = EscapedCount > 0 ? ERoundOutcome::Victory : ERoundOutcome::Defeat;
    if (Outcome == ERoundOutcome::Playing) return;
    // 결과 문구를 오래 띄우지 않고, 화면이 까맣게 사라지면 바로 로비(결산 화면)로 갑니다.
    ReturnAt = GetWorld()->GetTimeSeconds() + ReturnFadeTime;
    OnRep_Outcome();
    for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
    {
        It->StopRepairOnServer();
        if (auto* Inventory = It->GetInventory())
        {
            if (auto* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
            Inventory->SetLocked(true);
        }
    }
    ForceNetUpdate();
    UE_LOG(LogTemp, Log, TEXT("[Round][Server] Result=%s Escaped=%d/%d"), Outcome == ERoundOutcome::Victory ? TEXT("Victory") : TEXT("Defeat"), EscapedCount, PlayerCount);
    // 구매 아이템을 다음 판 몫으로 바꾸고, 승리면 탈출한 사람에게 상금을 보냅니다.
    FShopRules::SettleRound(GetWorld(), Outcome);
}
void ARoundState::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority()) return;
    StartupSeconds += DeltaSeconds;
    UpdatePlayersLoaded();
    if (Outcome == ERoundOutcome::Playing)
        if (OfferedSubMissions.IsValidIndex(ActiveSubMission))
            if (USubMission* Mission = OfferedSubMissions[ActiveSubMission]; Mission && Mission->IsActive()) Mission->TickMission(DeltaSeconds);
    auto* Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
    // 맵 이동 중 아직 도착하지 않은 동료 때문에 결과가 조기 확정되지 않게 합니다.
    if (StartupSeconds >= 3 && (!Sessions || !Sessions->IsAwaitingPlayers() || StartupSeconds >= 60)) Evaluate();
    if (Outcome != ERoundOutcome::Playing && !bReturnRequested && GetWorld()->GetTimeSeconds() >= ReturnAt)
    {
        // A busy session has not accepted the request; retry next tick instead of getting stuck.
        if (Sessions) bReturnRequested = Sessions->ReturnPartyToLobby();
    }
}
void ARoundState::OnRep_Outcome()
{
    if (Outcome == ERoundOutcome::Playing || GetNetMode() == NM_DedicatedServer) return;
    // 소리까지 함께 줄이며 까맣게 두고, 로비로 넘어갈 때 로딩 화면이 이어받습니다.
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (APlayerController* PC = It->Get(); PC && PC->IsLocalController() && PC->PlayerCameraManager)
        {
            // 이미 까매진 화면(리프트를 타고 떠난 사람)은 지금 어두운 정도에서 이어 가야 합니다. 0부터 다시 시작하면
            // 잠깐 화면이 밝아져 내려가는 리프트가 보였다가 다시 까매집니다.
            const float From = FMath::Clamp(PC->PlayerCameraManager->FadeAmount, 0.f, 1.f);
            PC->PlayerCameraManager->StartCameraFade(From, 1.f, ReturnFadeTime * (1.f - From), FLinearColor::Black, true, true);
        }
}

void ARoundState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARoundState, Outcome);
    DOREPLIFETIME(ARoundState, ReturnAt);
    DOREPLIFETIME(ARoundState, EscapedCount);
    DOREPLIFETIME(ARoundState, PlayerCount);
    DOREPLIFETIME(ARoundState, bAllPlayersLoaded);
    DOREPLIFETIME(ARoundState, LoadedPlayers);
    DOREPLIFETIME(ARoundState, ExpectedPlayers);
    DOREPLIFETIME(ARoundState, SoldValue);
    DOREPLIFETIME(ARoundState, SoldCount);
    DOREPLIFETIME(ARoundState, RoundStartServerTime);
    DOREPLIFETIME(ARoundState, Quota);
    DOREPLIFETIME(ARoundState, QuotaProgress);
    DOREPLIFETIME(ARoundState, QuotaRound);
    DOREPLIFETIME(ARoundState, bQuotaFilledBefore);
    DOREPLIFETIME(ARoundState, EarnedPaid);
    DOREPLIFETIME(ARoundState, KeycardState);
    DOREPLIFETIME(ARoundState, bExitOnMap);
    DOREPLIFETIME(ARoundState, SubMissions);
    DOREPLIFETIME(ARoundState, ActiveSubMission);
    DOREPLIFETIME(ARoundState, bGeneratorsOnMap);
    DOREPLIFETIME(ARoundState, bLandfillOnMap);
    DOREPLIFETIME(ARoundState, bAltarOnMap);
    DOREPLIFETIME(ARoundState, bSoundNestOnMap);
}
