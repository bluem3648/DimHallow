#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/SubMission.h"
#include "RoundState.generated.h"

UENUM(BlueprintType)
enum class ERoundOutcome : uint8 { Playing, Victory, Defeat };

/** Where the escape keycard is in the round */
UENUM(BlueprintType)
enum class EKeycardState : uint8
{
	/** The team has not earned enough this round yet */
	Waiting,
	/** Enough of the quota was earned this round: the keycard dispenser in the shelter prints it at the press of a button */
	Ready,
	/** The keycard has been printed and is somewhere on the map */
	Delivered,
	/** The keycard is in the exit's control box */
	Inserted
};

// 서버가 한 판의 결과를 한 번 확정합니다. 맵 재생성 시 모든 상태도 초기화됩니다.
UCLASS()
class DIMHALLOW_API ARoundState : public AActor
{
    GENERATED_BODY()
public:
    ARoundState();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static ARoundState* Find(const UWorld* World);
    static bool IsPlaying(const UWorld* World);
    // 모든 플레이어가 게임 맵 로딩을 마쳤는지. 로딩 화면이 이 값을 기다립니다.
    static bool AreAllPlayersLoaded(const UWorld* World);
    void Evaluate();
    UPROPERTY(ReplicatedUsing=OnRep_Outcome, BlueprintReadOnly) ERoundOutcome Outcome = ERoundOutcome::Playing;
    /** Server time the party is sent back to the lobby, once the round has ended and the screen has faded out */
    UPROPERTY(Replicated, BlueprintReadOnly) double ReturnAt = 0;
    /** How long every screen takes to fade to black when the round ends; the party goes to the lobby (and its results screen) right after */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round", meta=(ClampMin="0.1", Units="s")) float ReturnFadeTime = 2.5f;
    /** Fades this computer's screens to black when the round ends */
    UFUNCTION() void OnRep_Outcome();
    UPROPERTY(Replicated, BlueprintReadOnly) int32 EscapedCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 PlayerCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) bool bAllPlayersLoaded = false;
    // 로딩 화면 진행률용: 로딩을 마친 인원과 이번 판에 들어올 전체 인원
    UPROPERTY(Replicated, BlueprintReadOnly) int32 LoadedPlayers = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 ExpectedPlayers = 0;
    // 이번 판에 판매기에 판 상품 값의 합. 클리어하면 정산 때 살아서 탈출한 모두가 이 금액을 각각 받습니다.
    UPROPERTY(Replicated, BlueprintReadOnly) int32 SoldValue = 0;
    // 서버: 판매한 상품 값을 이번 판 판매 수익에 더합니다.
    void AddSoldValue(int32 Amount);
    // 이번 판에 판매기에 넣은 상품 개수. 결산 화면에 보여 줍니다.
    UPROPERTY(Replicated, BlueprintReadOnly) int32 SoldCount = 0;
    // 서버: 모두 로딩을 마친 시각. 결산 화면의 진행 시간을 여기서부터 잽니다.
    double RoundStartTime = 0;
    /** Server time everyone finished loading, the same on every machine; negative before that. The quota monitor counts from it */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") double RoundStartServerTime = -1.0;
    /** Money the team must earn over UShopSettings::QuotaRounds rounds, or the room starts over */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") int32 Quota = 0;
    /** Which of the quota's rounds this is, from 1 */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") int32 QuotaRound = 1;
    /** How much of the quota is filled, earlier rounds included. Never more than Quota. This round's part only stays if the team escapes */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") int32 QuotaProgress = 0;
    /** Whether the quota was already filled in an earlier round. The keycard is then ready from the start, and earnings are all extra */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") bool bQuotaFilledBefore = false;
    /** Money paid into the room this round by sales and commissions. Everything earned goes in at once */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") int32 EarnedPaid = 0;
    /** Where the escape keycard is */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") EKeycardState KeycardState = EKeycardState::Waiting;
    /**
     *  Server: money earned this round, from a sale or a commission. All of it goes into the room money at once, and it also counts
     *  towards the quota (up to the quota). Earning GetKeycardTarget() this round readies the escape keycard at the shelter's dispenser
     */
    void AddQuotaProgress(int32 Amount);
    /** This round's commissions (sub-missions) on the terminal's list and where each stands, for the terminal and the monitors */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") TArray<FSubMissionStatus> SubMissions;
    /** Bell every player hears when the team takes or finishes a commission */
    UPROPERTY(EditDefaultsOnly, Category="Round|Sub Missions") TObjectPtr<class USoundBase> CommissionSound;
    /** Every machine: rings the commission bell */
    UFUNCTION(NetMulticast, Unreliable) void MulticastCommissionBell();
    /** Commission the team has taken, as an index into SubMissions, or INDEX_NONE. Only one at a time */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") int32 ActiveSubMission = INDEX_NONE;
    /** If true, the field map shows where the generators are. Set while the generator commission is taken */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") bool bGeneratorsOnMap = false;
    /** True while a landfill commission is taken: the field map marks the landfill pits */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") bool bLandfillOnMap = false;
    /** True while the ritual commission is taken: the field map marks the ritual altars */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") bool bAltarOnMap = false;
    /** True while the phonograph commission is taken: the field map marks the sound seekers' nest */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Sub Missions") bool bSoundNestOnMap = false;
    /** Server: passes Event to the commission in progress. Use USubMission::Notify */
    void NotifySubMissions(FName Event, AActor* Source, int32 Amount);
    /** Server: a commission moved along, was taken or was given up */
    void OnSubMissionChanged(int32 Index, const FSubMissionStatus& Status);
    /** Server: puts this round's commissions on the terminal's list. Called once when everyone has loaded */
    void StartSubMissions();
    /** Server: the team takes the commission at Index. False if one is already in progress or it is not on offer */
    bool AcceptSubMission(int32 Index);
    /** Server: the team gives up the commission in progress. It cannot be taken again. False if none is in progress */
    bool AbandonSubMission();
    /** Server: sets whether the field map shows the generators */
    void SetGeneratorsOnMap(bool bShow);
    /** Server: shows or hides the landfill pits on the field map */
    void SetLandfillOnMap(bool bShow);
    /** Server: shows or hides the ritual altars on the field map */
    void SetAltarOnMap(bool bShow);
    /** Server: shows or hides the sound seekers' nest on the field map */
    void SetSoundNestOnMap(bool bShow);
    /**
     *  Server: sends Count items of Class to the team: up the shelter's start lift, or laid in front of the first player standing
     *  on maps without one. Returns the items laid at once (none when the lift brings them)
     */
    TArray<class AItemBase*> DeliverItems(TSubclassOf<class AItemBase> Class, int32 Count);
    /** Server: commissions on the terminal's list, in the same order as SubMissions */
    UPROPERTY(Transient) TArray<TObjectPtr<class USubMission>> OfferedSubMissions;
    /** True once anyone on the team has picked up the escape keycard this round: from then on the field map shows the exit to everyone */
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Round|Quota") bool bExitOnMap = false;
    /** Server: shows the exit on everyone's field map for the rest of the round. Called when a keycard is picked up */
    void RevealExitOnMap();
    /** Server: records where the keycard is now */
    void SetKeycardState(EKeycardState State);
    /** Returns true once the quota is filled */
    bool IsQuotaMet() const { return Quota <= 0 || QuotaProgress >= Quota; }
    /** Returns true while this is the quota's last round and it is still short: leaving now starts the room over */
    bool WouldLeavingWipeRoom() const;
    /** Server: readies the keycard at once if the quota was filled in an earlier round. Called once when everyone has loaded */
    void StartKeycard();
    /** Money to earn this round before the escape keycard is printed */
    int32 GetKeycardTarget() const;
    /** Money still to earn this round before the escape keycard is printed: 0 once the target is reached or the whole quota is filled */
    int32 GetKeycardMoneyLeft() const;
    /** Seconds since everyone finished loading on this machine's clock, or 0 before that */
    float GetElapsedSeconds() const;
    virtual void BeginPlay() override;
private:
    /** Server: the quota has just been filled. Readies the keycard at the shelter's dispenser, or lays it by a player on maps without one */
    void DeliverKeycard();
    // 서버: 맵에 도착한 모든 플레이어가 로딩 완료를 알렸는지 확인합니다.
    void UpdatePlayersLoaded();
    bool bReturnRequested = false;
    float StartupSeconds = 0;
};
