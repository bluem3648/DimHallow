#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "Interaction/LiftRideSound.h"
#include "Interaction/LiftCage.h"
#include "ExitGateActor.generated.h"

// 제어함에 키카드를 꽂으면 탈출할 수 있는 출구입니다. 발전기는 2026-12-19부터 탈출 조건이 아니라 의뢰입니다(발전기 수는 결산용으로만 셉니다).
UCLASS(Blueprintable)
class DIMHALLOW_API AExitGateActor : public AActor, public IInteractable
{
    GENERATED_BODY()
public:
    AExitGateActor();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual FText GetInteractionText_Implementation() const override;
    bool TryEscape(class ADimhallowCharacter* Character);
    void RefreshObjectives();
    UFUNCTION(BlueprintPure, Category="Escape") bool IsUnlocked() const { return bUnlocked; }
    UFUNCTION(BlueprintPure, Category="Escape") bool IsEveryoneEscaped() const { return TotalPlayers > 0 && EscapedPlayers == TotalPlayers; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetPoweredCount() const { return PoweredCount; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetRequiredCount() const { return RequiredCount; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetEscapedPlayers() const { return EscapedPlayers; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetTotalPlayers() const { return TotalPlayers; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetDownedPlayers() const { return DownedPlayers; }
    /** Whether this exit sits in a module with a hatch and a lift. Without one (test maps) pressing E at the gate escapes at once */
    bool UsesLift() const { return LiftActor != nullptr; }
    /** Server time the lift of this world was sent down, or negative while it wasn't. From then on nobody can be revived. Same on every machine */
    static double GetDepartTime(const UWorld* World);
    /** Words put before the exit's prompts while leaving would start the room over (last round, quota short), or empty */
    static FString GetWipeWarning(const UWorld* World);
    /** Whether a character stands on the lift deck */
    bool IsOnLift(const class ADimhallowCharacter* Character) const;
    /** Development only: where a test command puts a player. On the lift facing its button once the lift is all the way up,
     *  otherwise beside the hatch. Returns the floor point under that spot and the view looking at the button or the hatch */
    bool GetTestStandSpot(FVector& OutFloor, FRotator& OutView) const;
    // 아무도 탈출하지 못한 채 남은 플레이어가 전부 기절하면 패배입니다. 한 명이라도 탈출했으면 승리로 봅니다.
    UFUNCTION(BlueprintPure, Category="Escape") bool IsTeamWiped() const { return TotalPlayers > 0 && EscapedPlayers == 0 && DownedPlayers == TotalPlayers; }
    /** Whether this exit also needs the escape keycard in its control box. True for exits in a module with a control box */
    UFUNCTION(BlueprintPure, Category="Escape|Keycard") bool NeedsKeycard() const { return bRequiresKeycard; }
    /** Whether the keycard is in */
    UFUNCTION(BlueprintPure, Category="Escape|Keycard") bool IsKeycardIn() const { return bKeycardIn; }
    /** Server: puts the keycard in the character's hands into the control box. Returns false if they hold none or it is already in */
    bool InsertKeycard(class ADimhallowCharacter* Character);
    /** Server, tests and development only: requires the keycard or not, as if the exit had a control box */
    void SetRequiresKeycard(bool bRequires);
    /** Server, development only: puts the keycard in without one in hand */
    void DebugInsertKeycard();
protected:
    /** Whether the exit opens only with the keycard in. Set when the slot is put on the module's control box */
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) bool bRequiresKeycard = false;
    /** Whether the keycard is in the control box */
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) bool bKeycardIn = false;
    /** The card slot on the control box, made by the server */
    UPROPERTY(Transient) TObjectPtr<class AExitKeySlot> KeySlot;
    /** Where the card slot sits on the control box, in the box's space: below the generator lamps on its front (+X) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard", meta=(Units="cm")) FVector KeySlotOffset = FVector(25.5f, 0.0f, 125.0f);
    /** Played at the control box as the keycard goes in */
    UPROPERTY(EditDefaultsOnly, Category="Escape|Keycard") TObjectPtr<class USoundBase> KeycardSound;
    /** Plays the keycard sound on every machine */
    UFUNCTION(NetMulticast, Unreliable) void MulticastPlayKeycardSound();
    /** The module's control box, or null in test maps without one */
    const class AStaticMeshActor* FindControlBox() const;
    /** Server: puts the card slot on the control box, if there is one */
    void SpawnKeySlot();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape") TObjectPtr<class UStaticMeshComponent> ExitMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape") TObjectPtr<class UTextRenderComponent> Sign;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) bool bUnlocked = false;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) int32 PoweredCount = 0;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) int32 RequiredCount = 0;
    UPROPERTY(Replicated) int32 EscapedPlayers = 0;
    UPROPERTY(Replicated) int32 TotalPlayers = 0;
    UPROPERTY(Replicated) int32 DownedPlayers = 0;
    /** Played at the gate when the last generator unlocks it, loud enough to carry across much of the map. */
    UPROPERTY(EditDefaultsOnly, Category="Escape|Sound") TObjectPtr<class USoundBase> OpenSound;
    UPROPERTY(EditDefaultsOnly, Category="Escape|Sound", meta=(ClampMin="1", Units="cm")) float OpenSoundRadius = 6000.f;
    /** Server time the hatch started opening and the lift started down, or negative while they haven't. Every machine runs the
     *  doors and the lift from these, so they move the same everywhere */
    UPROPERTY(Replicated) double OpenStartTime = -1.0;
    UPROPERTY(Replicated) double DepartTime = -1.0;
    /** The module's hatch leaves and lift, moved by this gate, and where they started */
    UPROPERTY(Transient) TArray<TObjectPtr<AActor>> HatchDoors;
    TArray<FTransform> HatchDoorStarts;
    UPROPERTY(Transient) TObjectPtr<AActor> LiftActor;
    FTransform LiftStart;
    /** Button on the lift's post. Pressing it with every living player aboard sends the lift down */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape|Lift") TObjectPtr<class UStaticMeshComponent> LiftButton;
    /** Invisible walls that keep the riders on the lift while it goes down */
    UPROPERTY(EditAnywhere, Category="Escape|Lift") FLiftCage Cage;
    /** Warning lamps on the hatch frame and the light shining up out of the shaft, lit while the exit is open */
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> FrameLamps;
    UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> FrameLights;
    UPROPERTY(Transient) TObjectPtr<class USpotLightComponent> ShaftLight;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> FrameLampMaterials;
    /** How long the hatch takes to swing open (slowly, like a machine), the wait before it starts, how long the lift takes to come
     *  up once the hatch is mostly open, and how long it takes to go down */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0.5", Units="s")) float HatchOpenTime = 8.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0", Units="s")) float HatchDelay = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0.5", Units="s")) float LiftRiseTime = 5.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0.5", Units="s")) float LiftDescendTime = 6.0f;
    /** How high the lift rises from the shaft floor to stand flush with the pad */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0", Units="cm")) float LiftTravel = 135.0f;
    /** How long the riders' screens take to fade to black once the lift starts down; they escape when it is black */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0.1", Units="s")) float DepartFadeTime = 3.0f;
    /** Colour and brightness of the frame lamps */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift") FLinearColor FrameLampColor = FLinearColor(1.0f, 0.45f, 0.05f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lift", meta=(ClampMin="0", Units="cd")) float FrameLightIntensity = 25.0f;
    /** Server time a press of the button showed last, so it pops back out */
    double ButtonPressedAt = -1.0;
    float RefreshTimer = 0.0f;
    bool bFadedOut = false;
    FTimerHandle DepartTimer;
    /** Finds the hatch and the lift in this module and the lamps' places on the pad */
    void FindLift();
    /** Moves the hatch and the lift and lights the lamps for this moment of the sequence */
    void UpdateLift();
    double GetServerTime() const;
    /** Hatch opening 0..1 and lift height above its start, for this moment */
    float GetHatchOpen(double Now) const;
    float GetLiftHeight(double Now) const;
    /** Server: everyone still standing escapes. They were all aboard when the button was pressed */
    void FinishDeparture();
    /** Living players on the lift and in total */
    void CountRiders(int32& OutAboard, int32& OutAlive) const;
    /** Indicator lamps on the exit's control box, one per generator. Each turns green as a generator comes on.
     *  Placed over the three lamps of the module's SM_Exit_ControlBox; nothing shows if the module has none */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape|Lamps") TArray<TObjectPtr<class UStaticMeshComponent>> IndicatorLamps;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape|Lamps") TArray<TObjectPtr<class UPointLightComponent>> IndicatorLights;
    /** Lit and dark lamp colours, and the light a lit lamp throws on the box (0 for none: the lamps only glow) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lamps") FLinearColor IndicatorOnColor = FLinearColor(0.15f, 1.0f, 0.2f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lamps") FLinearColor IndicatorOffColor = FLinearColor(0.35f, 0.02f, 0.01f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Lamps", meta=(ClampMin="0", Units="cd")) float IndicatorLightIntensity = 0.f;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> IndicatorMaterials;
    /** Finds the control box in this module and puts the lamps over it */
    void PlaceIndicatorLamps();
    /** Lights as many lamps as generators are running */
    void RefreshIndicatorLamps();
    /** How long the siren wails once the hatch starts opening. 0 for none */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="0", Units="s")) float SirenDuration = 25.0f;
    /** How loud the siren is for players */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="0")) float SirenVolume = 0.8f;
    /** How far players hear the siren and the hatch motor */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="1", Units="cm")) float SirenSoundRadius = 8000.f;
    /** How far monsters hear the hatch and the siren while they sound. Draws sound-seeking monsters to the exit */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="0", Units="cm")) float SirenNoiseRadius = 6000.f;
    /** How often monsters are told about the alarm while it sounds */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="0.1", Units="s")) float SirenNoiseInterval = 1.0f;
    /** Siren, made in code, playing on every machine while it sounds */
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> SirenAudio;
    /** Big machine press heard while the hatch swings open, ending in a slam as it opens fully */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound") TObjectPtr<class USoundBase> HatchSound;
    /** Seconds into HatchSound where the hatch is fully open: its last slam. Lined up with the end of HatchOpenTime */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound", meta=(ClampMin="0", Units="s")) float HatchSoundOpenedAt = 9.71f;
    /** How loud the hatch press is */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound", meta=(ClampMin="0")) float HatchSoundVolume = 1.0f;
    /** If true, this machine has played the hatch press for the current opening */
    bool bHatchSoundPlayed = false;
    /** Every machine: plays the hatch press so its last slam lands as the hatch opens fully */
    void UpdateHatchSound(double Since);
    /** Lift motor while the lift moves, from the start of the ride */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound") TObjectPtr<class USoundBase> LiftMoveSound;
    /** Lift stopping and locking at the top */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound") TObjectPtr<class USoundBase> LiftArriveSound;
    /** Seconds into LiftArriveSound where the lift stops, so it starts that long before the lift reaches the top */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound", meta=(ClampMin="0", Units="s")) float LiftArriveLead = 1.2f;
    /** How far players hear the lift */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound", meta=(ClampMin="1", Units="cm")) float LiftSoundRadius = 3000.f;
    /** How loud the lift is */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound", meta=(ClampMin="0")) float LiftSoundVolume = 1.0f;
    /** Lift coming up out of the shaft */
    FLiftRideSound LiftRiseSound;
    /** Lift going down with the escapers, cut off when the map is left */
    FLiftRideSound LiftDescendSound;
    /** Every machine: plays the lift's motor on the way up and down */
    void UpdateLiftSounds(double Now, double Since);
    /** Height of the generator status sign above the shaft floor, floating over the hatch, and its text size */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sign", meta=(ClampMin="0", Units="cm")) float SignHeight = 520.f;
    /** Text size of the generator status sign over the hatch */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sign", meta=(ClampMin="1", Units="cm")) float SignWorldSize = 40.f;
    /** How far around the blinking frame lamps light-seeking monsters see their glow (up into the air, over the plinth and barriers) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Alarm", meta=(ClampMin="0", Units="cm")) float LampGlowDistance = 600.f;
    /** Make the frame lamps lights monsters see while the exit is open */
    UPROPERTY(Transient) TArray<TObjectPtr<class ULightSourceComponent>> FrameLightSources;
    /** Server time monsters were last told about the alarm */
    double LastAlarmNoiseTime = -1.0;
    /** Starts and stops the siren and the hatch motor for this moment, and lets monsters hear them */
    void UpdateAlarm(double Now);
    /** Unlock state this machine last showed, so the sound plays once per unlock and not for players joining later. */
    bool bShownUnlocked = false;
    UFUNCTION() void OnRep_Objectives();
};
