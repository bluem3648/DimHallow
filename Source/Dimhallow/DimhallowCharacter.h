// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Interaction/RepairSkillCheck.h"
#include "Interaction/MovingSound.h"
#include "DimhallowCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class AItemBase;
class UStaticMeshComponent;
class AGeneratorActor;
class UInventoryComponent;
class UTexture2D;
class UAnimSequenceBase;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class ADimhallowCharacter : public ACharacter
{
	GENERATED_BODY()
	friend class FDisconnectInventoryTest;
	friend class FItemPhysicsTest;
	friend class FShoppingCartTest;
	friend class FHolsterTest;
	friend class FGeneratorInteractionTest;
	friend class FItemUseTest;
	friend class FGeneratorRepairTest;
	friend class FEscapeTest;
	friend class FDownedTest;
	friend class FPlayerLifeTest;
	friend class FVendingMachineTest;
	friend class FStartLiftSellTest;
	friend class FFaceClingerPullTest;
	friend class FPurchaseCarryOverTest;
	friend class FItemOutlineTest;
	friend class AExitGateActor;
	friend class ADimhallowPlayerController;

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Development only: camera that orbits the character to look at its third person body */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* DebugOrbitCamera;

	/** Faint shadowless light around the head so the nearby ground stays readable in the dark. Turned on only on the computer that controls this character, so each player sees only their own */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UPointLightComponent* NearSightLight;

protected:

	/** How far the near sight light reaches. Past this the dark takes over and a flashlight is needed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visibility|Near Sight", meta = (ClampMin = 0, Units = "cm"))
	float NearSightRadius = 700.0f;

	/** Brightness of the near sight light (unitless, 1 = full light color at the center). Too low and the lo-fi filter's black cut crushes it back to black */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visibility|Near Sight", meta = (ClampMin = 0))
	float NearSightIntensity = 0.5f;

	/** Falloff exponent of the near sight light. Higher keeps the center bright and drops off sharply near the edge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visibility|Near Sight", meta = (ClampMin = 0.1))
	float NearSightFalloffExponent = 2.0f;

	/** Height of the near sight light above the capsule center */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visibility|Near Sight", meta = (Units = "cm"))
	float NearSightHeight = 80.0f;

	/** Turns the near sight light on only for the character this machine looks through (its own, or the one it spectates) and applies the tuning values */
	void UpdateNearSightLight();

	/** Re-checks the near sight light when this pawn is possessed or released, since the controller may arrive after BeginPlay on clients */
	virtual void NotifyControllerChanged() override;

	/** Optional item granted once by the server when this pawn begins play. */
	UPROPERTY(EditDefaultsOnly, Category="Inventory|Starting Equipment")
	TSubclassOf<AItemBase> StartingItemClass;

	/** Grants the configured item through the regular replicated inventory. */
	virtual void BeginPlay() override;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

public:
	ADimhallowCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION(BlueprintPure, Category="Escape") bool HasEscaped() const { return bEscaped; }
	UFUNCTION(BlueprintPure, Category="Downed") bool IsDowned() const { return bDowned; }
	/** True once a downed player ran out of time; they stay downed and watch the others */
	UFUNCTION(BlueprintPure, Category="Downed") bool IsDead() const { return bDead; }
	/** Seconds a downed player has left before dying, or negative when not counting down */
	float GetBleedOutRemaining() const;
	/** How long a downed player can wait for a medkit before dying */
	float GetBleedOutTime() const { return BleedOutTime; }
	/** How far the downed player has held E to give up, 0 to 1, or -1 when not holding */
	float GetGiveUpProgress() const;
	/** Whether the right arm should hold the equipped item forward instead of swinging. */
	bool ShouldHoldItemForward() const;
	// 정상 플레이 제한 상태입니다. 기절 시 느린 이동만 별도로 허용합니다.
	bool IsOutOfPlay() const;
	/** Lying on the ground after a teammate's hit, until back on their feet: can't move, look round or use anything */
	bool IsKnockedDown() const;
	/** True in the lobby level, where held items can't be used */
	bool IsInLobbyLevel() const;
	/** Whether the player is running right now, not just holding the key while out of breath. The same on every machine */
	virtual bool IsSprintingNow() const { return false; }
	/** Knocked out but not dead, with a medkit in a pocket to get up by themselves. False while a monster holds them or a teammate carries them */
	bool CanReviveSelf() const;
	/** Whether the round must still wait for this knocked out player: they carry a medkit and the escape lift hasn't left. True even while something holds them for the moment */
	bool MayGetUpAlone() const;
	/** Development only: throws a bare-handed punch as a left click would */
	void TestPunch() { ServerPunch(); }
	/** Development only: presses or lets go of the left mouse button */
	void TestUseButton(bool bPressed) { if (bPressed) UseItemPressed(); else UseItemReleased(); }
	/** Development only: holds the punch pose this many seconds in, for frame by frame captures. Negative lets it play */
	float PunchTestElapsed = -1.0f;

	/** Where in the punch clip the pose is this frame, in seconds */
	float PunchClipTime = 0.0f;
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	/** True once the player has left the game and the pawn only waits to drop what it carried */
	bool IsLeaving() const { return bDisconnectDropPending; }
	bool CanPlay() const;
	/** Movement remains available while downed, but not after escape, disconnect or round end. */
	bool CanMoveInCurrentState() const;
	/** Speed cap used by server and autonomous movement prediction. */
	float GetDownedMoveSpeed() const { return DownedMoveSpeed; }
	/** Speed cap while the player has the field map (M) open, or a negative value while not reading */
	float GetMapReadingMoveSpeed() const;

	/** Local: opens or closes the field map for movement. Set here at once for prediction and sent to the server */
	void SetReadingMap(bool bReading);

	/** Returns true while the player has the field map (M) open */
	bool IsReadingMap() const { return bReadingMap; }
	/** Speed cap while the player carries the battery in both arms, or a negative value while not */
	float GetCarryMoveSpeed() const;

	/** Fastest this player may move while using the item in hand (bandage, medkit). Negative when not slowed */
	float GetItemUseMoveSpeed() const;

	/** Speed cap while pushing a shopping cart, or a negative value while not */
	float GetCartPushMoveSpeed() const;

	/** Speed cap while dragging a heavy item along the ground, or a negative value while not */
	float GetGrabDragMoveSpeed() const;

	/** The shopping cart this player pushes, on every machine, or null */
	class AShoppingCartActor* GetPushingCart() const { return PushingCart; }

	/** True while this player drags an item or pushes a cart by hand, as the server has it (on the server and the owning machine) */
	bool IsGrabbing() const { return GrabbedItem != nullptr || PushingCart != nullptr; }

	/** Rejects jumping in movement simulation as well as at the input boundary. */
	virtual bool CanJumpInternal_Implementation() const override;
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Downed") bool DownPlayer();
	/** Server: kills a player outright, with no bleed-out window to be revived in. The edge field's hand uses it */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Downed") bool KillPlayer();
	// 서버: 기절한 플레이어를 ReviveHealthFraction 체력으로 일으킵니다. 구급상자가 호출합니다.
	bool ReviveOnServer();
	/** Server: brings a player who died for good back onto their feet at this spot of floor, with empty hands. Used by the church altar */
	bool ReturnFromDeathOnServer(const FVector& Floor, float Yaw);
	// 탈출했거나 죽은 로컬 플레이어의 관전 대상입니다. 기절 시에는 자기 시점을 유지합니다.
	UFUNCTION(BlueprintPure, Category="Downed") ADimhallowCharacter* GetSpectateTarget() const { return SpectateTarget.Get(); }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION(BlueprintPure, Category="Generator") AGeneratorActor* GetRepairGenerator() const { return RepairGenerator; }
	UFUNCTION(BlueprintPure, Category="Generator") AGeneratorActor* GetDisplayGenerator() const;
	UFUNCTION(BlueprintPure, Category="Generator") FRepairSkillCheck GetSkillCheck() const { return SkillCheck; }
	UFUNCTION(BlueprintPure, Category="Generator") double GetRepairClock() const;
	void BeginRepairOnServer(AGeneratorActor* Generator);
	void ClearRepairOnServer();
	void StopRepairOnServer();

	/** Generator this player is seen repairing, on every machine, so others see them lean in with their hands on it */
	UFUNCTION(BlueprintPure, Category="Generator") AGeneratorActor* GetRepairPoseGenerator() const { return RepairPoseGenerator; }

	/** Server, for tests: starts repairing the generator as if the player pressed E at it. Returns false if it can't be repaired from here */
	UFUNCTION(BlueprintCallable, Category="Generator|Debug") bool DebugStartRepair(AGeneratorActor* Generator);

	/** Server: a monster grabs this player. Input is locked and the view turns to the monster's head until EndExecutionOnServer */
	void BeginExecutionOnServer(AActor* Monster);

	/** Server: the monster lets go. The caller then downs the player */
	void EndExecutionOnServer();

	/** Returns true while a monster is executing this player */
	bool IsBeingExecuted() const { return Executor != nullptr; }
	/** Held by a monster, or let go a moment ago: no monster grabs them now */
	bool IsGrabProtected() const;

	/** After a monster lets go (hit mid-execution), how long no monster can grab this player again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0, Units = "s"))
	float ExecutionReleaseGrace = 3.0f;

	/** Server world time a monster last let go of this player, or negative */
	double ExecutionReleaseTime = -1.0;

	/** Monster holding this player right now, or null */
	AActor* GetCaptor() const { return Executor; }

	/** Development only: like holding E on the teammate's face clinger (nullptr lets go) */
	void TestPullMask(ADimhallowCharacter* Victim) { bPullingMask = Victim != nullptr; ServerPullMask(Victim); }

	/** Server: the face clinger jumps onto this player's face, or comes off it with nullptr. Walking only, no items, until it comes off */
	void SetClingingMaskOnServer(AActor* Mask);

	/** Server: a teammate just tore the face clinger off this player's face; they stagger back a little, away from From */
	void StaggerBackOnServer(const FVector& From);

	/** Server: throws this player away from a point and up, such as out of the sell machine's open shaft */
	void LaunchAwayOnServer(const FVector& From, float Speed, float Hop);

	/** Returns how far this player can reach an interactable */
	float GetInteractionDistance() const { return InteractionDistance; }

	/** Downed teammate this player carries over the shoulder, on every machine, or null */
	ADimhallowCharacter* GetCarriedTeammate() const { return CarriedTeammate; }

	/** Teammate carrying this downed player over the shoulder, on every machine, or null */
	ADimhallowCharacter* GetShoulderCarrier() const { return ShoulderCarrier; }

	/** True while something rides on this player's left shoulder: a downed teammate, or a load such as the drum */
	bool IsShoulderCarrying() const;

	/** Speed cap while carrying a teammate over the shoulder, or a negative value while not */
	float GetTeammateCarryMoveSpeed() const;

	/** Whether this player could lift that downed teammate onto the shoulder right now */
	bool CanCarryTeammate(const ADimhallowCharacter* Teammate) const;

	/** Server: lifts a downed teammate onto this player's shoulder, or with nullptr sets the carried one down in front. Returns true if it changed */
	bool SetCarriedTeammateOnServer(ADimhallowCharacter* Teammate);

	/** How far E has been held on a downed teammate to lift them, 0 to 1, or -1 when not holding */
	float GetCarryHoldProgress() const;

	/** Arms-only mesh drawn in the player's own view in place of the whole body. Others still see the whole body, and its shadow shows to the player too.
	 *  Left empty (or missing), the first-person mesh keeps whatever the blueprint gives it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|FirstPerson")
	TSoftObjectPtr<USkeletalMesh> FirstPersonArmsMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Player/SKM_Player_Arms.SKM_Player_Arms")));

	/** Upper-body motion while something rides on the left shoulder. The legs keep walking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Shoulder")
	TObjectPtr<UAnimSequenceBase> ShoulderCarryAnimation;

	/** How fast the shoulder carry motion blends in and out, in full blends per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Shoulder", meta = (ClampMin = 0.1))
	float ShoulderCarryBlendSpeed = 4.0f;

	/** Shoulder bone the seat for the load is taken from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Shoulder")
	FName ShoulderSeatBone = TEXT("upperarm_l");

	/** Neck bone the seat for the load is taken toward */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Shoulder")
	FName ShoulderSeatNeckBone = TEXT("neck_01");

	/** Where the seat sits between the shoulder bone (0) and the neck bone (1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Shoulder", meta = (ClampMin = 0, ClampMax = 1))
	float ShoulderSeatTowardNeck = 0.35f;

	/** How long E is held on a downed teammate to lift them onto the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, Units = "s"))
	float CarryTeammateHoldTime = 1.0f;

	/** Fastest a player carrying a teammate can move: walking, never running */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, Units = "cm/s"))
	float CarryTeammateMoveSpeed = 250.0f;

	/** How far past the interaction distance a downed teammate can still be lifted, from the carrier's middle to theirs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, Units = "cm"))
	float CarryTeammateReachSlack = 100.0f;

	/** How far the carried teammate's middle sits above the seat on the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (Units = "cm"))
	float CarriedTeammateLift = 0.0f;

	/** Turn of the carried teammate from the way the carrier faces: 180 lays the head down the carrier's back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (Units = "deg"))
	float CarriedTeammateYaw = 180.0f;

	/** How far in front of the carrier, past both bodies, the teammate is set down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, Units = "cm"))
	float CarryTeammateDropDistance = 20.0f;

	/** How far the carried teammate's upper body folds over the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float CarriedFoldAngle = 72.0f;

	/** How far the carried teammate's head drops on top of the fold */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float CarriedHeadDrop = 30.0f;

	/** How far the carried teammate's arms and legs sway */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, Units = "deg"))
	float CarriedSwingAngle = 9.0f;

	/** How many times a second the carried teammate's arms and legs sway */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0))
	float CarriedSwingRate = 1.3f;

	/** How far the carried teammate's legs trail, as a share of hanging straight down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Carry|Teammate", meta = (ClampMin = 0, ClampMax = 1))
	float CarriedLegTrail = 0.55f;

	/** The little hop back after the mask is torn off: how fast backwards, and how high */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mask|Pull", meta = (ClampMin = 0, Units = "cm/s"))
	float MaskPulledStaggerSpeed = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mask|Pull", meta = (ClampMin = 0, Units = "cm/s"))
	float MaskPulledStaggerHop = 0.0f;

	/** Owner: plays the stagger the server started, so the player's own movement doesn't fight it */
	UFUNCTION(Client, Reliable)
	void ClientStaggerBack(FVector Launch);

	/** Owner: blood floods in from the screen edges after a monster's hit the player lived through, then fades */
	UFUNCTION(Client, Reliable)
	void ClientMonsterHitBlood();

	/** How far blood creeps in from the screen edges when a monster hits you and you live */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Hurt", meta = (ClampMin = 0, ClampMax = 1))
	float MonsterHitBlood = 0.7f;

	/** Blood still to be shown from a monster's hit, taken up on the next tick */
	float PendingHitBlood = 0.0f;

	/** The face clinger on this player's face, on every machine, or nullptr */
	AActor* GetClingingMask() const { return ClingingMask; }

public:

	/** True while this machine shows this character's own third-person body rather than its first-person view: the orbit test camera, or spectating someone else */
	bool IsShowingOwnBody() const;

	/** True when this machine looks through this character's first-person view: its own player, or a dead or escaped player spectating it */
	bool IsViewedInFirstPersonHere() const;

	/** The controller on this machine whose screen shows this character's first-person view right now: its own player, or a player spectating it. Null when no screen here does */
	APlayerController* GetFirstPersonViewer() const;

	/** Called on this machine when a spectator here starts or stops watching this character, so the view-only effects follow the camera */
	void OnFirstPersonViewerChanged();

	/** Speed cap while a face clinger is on, or a negative value while nothing is */
	float GetClingMoveSpeed() const { return ClingingMask ? ClingMoveSpeed : -1.0f; }

	/** Walking speed with a face clinger on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|FaceClinger", meta = (ClampMin = 0, Units = "cm/s"))
	float ClingMoveSpeed = 160.0f;

	/** How strong the blood at the edges of the view is while a face clinger is on, pulsing a little around it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|FaceClinger", meta = (ClampMin = 0, ClampMax = 1))
	float ClingBlood = 0.55f;

	/** How far blood creeps in from the screen edges when a teammate knocks you over; it fades while you get back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta = (ClampMin = 0, ClampMax = 1))
	float KnockDownBlood = 0.6f;

	/** Share of the time to going down, with a face clinger on, after which the victim's own view starts to turn red */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|FaceClinger", meta = (ClampMin = 0, ClampMax = 1))
	float ClingRedStartProgress = 0.2f;

	/** How much green and blue are left in the victim's view just before they go down: lower is redder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|FaceClinger", meta = (ClampMin = 0, ClampMax = 1))
	float ClingRedGreenBlueGain = 0.3f;

	/** Heartbeats per second pulsing the red in the last stretch before going down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|FaceClinger", meta = (ClampMin = 0))
	float ClingRedPulseRate = 2.0f;

	/** The grabbed player's screen goes black once the monster's mouth is this close to their eyes, just before it closes over them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecutionBlackoutDistance = 28.0f;

	/** How fast the screen goes black */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, Units = "s"))
	float ExecutionBlackoutFadeTime = 0.08f;

	/** How long the screen takes to come back once the player is let go and downed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, Units = "s"))
	float ExecutionRecoverFadeTime = 0.8f;

	/** How long it takes to come round after an execution: the view starts drained of colour, dark at the edges and blurred, and clears */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0.1, Units = "s"))
	float ExecutionWakeTime = 4.0f;

	/** How much colour is left in the view at the start of coming round. 0 is grey */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float ExecutionWakeSaturation = 0.15f;

	/** How dark the edges of the view are at the start of coming round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, ClampMax = 2))
	float ExecutionWakeVignette = 1.4f;

	/** How dim the whole view is at the start of coming round. 1 is not dimmed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float ExecutionWakeBrightness = 0.45f;

	/** How blurred the view is at the start of coming round, as a depth of field blur size */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, Units = "Percent"))
	float ExecutionWakeBlur = 2.0f;

	/** Heartbeats felt while coming round: each one pulses the dark edges in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0))
	int32 ExecutionWakeHeartbeats = 3;

	/** How fast blood over the view fades once the monster stops hurting, in full strength per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0))
	float BloodFadeSpeed = 0.9f;

	/** Blood over the edges of this machine's own view, made the first time it's needed */
	UPROPERTY(Transient)
	TObjectPtr<class UBloodOverlayWidget> BloodOverlay;

	/** How strongly the whole view is washed red at a new wound, at full blood */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float BloodWashOpacity = 0.45f;

	/** How fast the red wash clears, in full strength per second. Faster than the blood itself, so the view clears first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0))
	float BloodWashFadeSpeed = 2.2f;

	/** How strong the monster wants the blood this frame, how strong it is on screen, and how red the whole view is */
	float BloodTarget = 0.0f;
	float BloodAmount = 0.0f;
	float BloodWash = 0.0f;

	/** Moves the blood on screen towards what the monster wants: up at once, down slowly. Local player only */
	void UpdateBlood(float DeltaSeconds);

	/** Whether the view is tinted red by a face clinger running out of time right now, and whether it went to black in its execution */
	bool bClingRedApplied = false;
	bool bClingExecuteDark = false;

	/** Turns the victim's own view redder and redder as a face clinger runs out their time, and clears it once it is off. Local player only */
	void UpdateClingRed();

	/** World time at which this machine's player started coming round, or a negative number when they aren't */
	float ExecutionWakeStartTime = -1.0f;

	/** Drains, darkens and blurs the view while coming round after an execution, clearing as it goes. Local player only */
	void UpdateExecutionWake();

	/** If true, this player's screen is blacked out by an execution */
	bool bExecutionBlackout = false;

	/** If true, the grabbed player's view has already snapped to the monster */
	bool bExecutionLookSnapped = false;

	/** If true, this machine's controls are blocked because a monster holds us. Blocks stack up, so each is taken and given back once */
	bool bExecutionBlocksInput = false;

	/** True while the screen is tinted red from being run through, so the tint is cleared once it fades */
	bool bHurtFlashing = false;

	/** True while the view is stuck to the executing monster's head (see AMonsterBase::LocksVictimView) */
	bool bViewLockedToMonster = false;

	/** True once the view rotation relative to the monster's head has been taken (see AMonsterBase::IsVictimViewSettled) */
	bool bViewHeadAxisTaken = false;

	/** View rotation in the head bone's own space. The view turns with the head so the head looks frozen on screen */
	FQuat ViewInHead = FQuat::Identity;

	/**
	 *  Local: while the executing monster holds the view (AMonsterBase::LocksVictimView), turns the view straight at its head and
	 *  tips it as far as its neck leans. The monster calls this again once its pose for the frame is done, so the head stays dead centre
	 */
	void RefreshExecutionView();

	/** Local: an executor that moves the victim itself turns their view here, once both are in place for the frame */
	void SetExecutionView(const FRotator& View);



	/** How fast the victim's view turns to the monster's head during an execution */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Downed|Execution", meta = (ClampMin = 0))
	float ExecutionLookSpeed = 14.0f;
	void TickRepairOnServer();
	void CancelRepair();

	// 서버의 PawnLeavingGame에서 호출합니다. 실패한 슬롯은 숨긴 폰이 보관하며 재시도합니다.
	// true이면 전부 처리했거나 월드 종료 중이므로 컨트롤러가 폰을 제거해도 됩니다.
	bool DropInventoryOnDisconnect();

	// 매 프레임 로컬 플레이어가 바라보는 대상을 갱신합니다.
	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetInteractionPrompt() const;

	// 소유 플레이어의 위젯이 슬롯 문구를 읽습니다. 내부 슬롯 번호는 0부터 시작합니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	FText GetInventorySlotText(int32 SlotIndex) const;

	// 슬롯 칸 안에 작게 표시할 아이템 상태(이름, 탄약 등). 빈 슬롯은 빈 문구입니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	FText GetInventorySlotItemLabel(int32 SlotIndex) const;

	// 슬롯 칸에 표시할 아이템 이미지. 빈 슬롯이나 이미지가 없는 아이템은 null입니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	UTexture2D* GetInventorySlotIcon(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventorySlotSelected(int32 SlotIndex) const;

	UInventoryComponent* GetInventory() const { return Inventory; }

	/** Returns the hidden sanity */
	class UFearComponent* GetFear() const { return Fear; }
	class UVoiceMimicComponent* GetVoiceMimic() const { return VoiceMimic; }
	class UFearSymptomComponent* GetFearSymptoms() const { return FearSymptoms; }

	/** The copy of the held item's mesh in the first person view, which only this player sees. Items that change their look while held,
	 *  such as the map, put their material on it */
	UStaticMeshComponent* GetLocalHeldMesh() const { return LocalHeldMesh; }

	/** The copy of the held item's mesh in this character's hand as other players see it. Items that look different in other hands,
	 *  such as the map that does not glow there, put their material on it */
	UStaticMeshComponent* GetThirdPersonHeldMesh() const { return ThirdPersonHeldMesh; }

	virtual void PostInitializeComponents() override;

protected:
	UPROPERTY(ReplicatedUsing=OnRep_Escaped) bool bEscaped = false;
	/** After escaping on the lift, how long the screen stays black before it opens on the teammates still playing. If the round ends
	 *  meanwhile it stays black into the loading screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape", meta=(ClampMin="0", Units="s"))
	float EscapeRevealDelay = 1.5f;
	UFUNCTION() void OnRep_Escaped();
	void EscapeOnServer();

	// 체력이 0이 되면 서버가 켭니다. BleedOutTime 안에 구급상자로 살리지 못하면 완전히 죽습니다(bDead).
	UPROPERTY(ReplicatedUsing=OnRep_Downed) bool bDowned = false;
	/** Set by the server when a downed player is not revived within BleedOutTime. Stays downed as well, so everything that counts
	 *  downed players still does; a dead player cannot move or be revived and watches the others instead */
	UPROPERTY(ReplicatedUsing=OnRep_Dead) bool bDead = false;
	/** Whether the player has the field map (M) open, which slows them to a walk. Replicated so movement prediction agrees */
	UPROPERTY(Replicated) bool bReadingMap = false;
	/** Fastest the player walks while the field map is open; running is not possible */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Field Map", meta = (ClampMin = 0, Units = "cm/s"))
	float MapReadingMoveSpeed = 150.0f;
	/** Server: the owner opened or closed the field map */
	UFUNCTION(Server, Reliable) void ServerSetReadingMap(bool bReading);
	/** Server time the player went down, for the countdown every machine shows; negative while standing */
	UPROPERTY(Replicated) double DownedServerTime = -1.0;
	/** How long a downed player can wait for a medkit before dying. 0 never dies */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta=(ClampMin="0", Units="s"))
	float BleedOutTime = 120.f;
	/** Runs out when the downed player dies */
	FTimerHandle BleedOutTimer;
	/** Server: the downed player dies */
	void DieOnServer();
	UFUNCTION() void OnRep_Dead();
	/** Bumped by the server each time a teammate knocks this player over; every machine starts the motion when it changes */
	UPROPERTY(ReplicatedUsing=OnRep_KnockDownCount) uint8 KnockDownCount = 0;
	/** World yaw the player faced when knocked over, so every machine lays the motion out the same way whatever the actor's rotation is doing */
	UPROPERTY(Replicated) float KnockDownYaw = 0.0f;
	UFUNCTION() void OnRep_KnockDownCount();
	/** Bumped by the server each time this player throws a punch; every machine plays it when it changes */
	UPROPERTY(ReplicatedUsing=OnRep_PunchCount) uint8 PunchCount = 0;
	UFUNCTION() void OnRep_PunchCount();
	UFUNCTION(Server, Reliable) void ServerPunch();

	/** Bare hand held on a floor item: grabs it and drags it along where the player looks */
	UFUNCTION(Server, Reliable) void ServerStartGrab(AItemBase* Item);

	/** Lets go of the item dragged by hand, or the cart pushed */
	UFUNCTION(Server, Reliable) void ServerStopGrab();

	/** Bare hand held on a shopping cart: takes the handle and pushes it in front */
	UFUNCTION(Server, Reliable) void ServerStartPushCart(class AShoppingCartActor* Cart);

	/** Server: keeps the pushed cart in front and lets go when the player can't push any more */
	void UpdateCartPushOnServer(float DeltaSeconds);

	/** Shopping cart pushed by this player, on every machine so movement prediction uses the same speed cap */
	UPROPERTY(Replicated)
	TObjectPtr<class AShoppingCartActor> PushingCart;

	/** Server: lets go of the dragged item, if any */
	void StopGrabOnServer();

	/** Server: stops using the item in hand and puts it in its slot, so the hands are free to drag or push */
	void PutAwayForGrabOnServer();

	/** Server: moves the dragged item's target along the look direction and lets go when it can't follow */
	void UpdateGrabOnServer(float DeltaSeconds = 0.0f);

	/** Server: pulls a heavy dragged item along the ground towards a point in front of the feet. Returns false when it is left behind */
	bool UpdateHeavyDragOnServer(float DeltaSeconds);

	/** Returns true if this item is too heavy to hold up and is dragged along the ground instead (or is carried in both arms) */
	bool IsDraggedAlongGround(const AItemBase* Item) const;

	/** Pulls the item dragged by hand towards a point in front of the eyes */
	UPROPERTY(VisibleAnywhere, Category="Player|Grab")
	TObjectPtr<class UPhysicsHandleComponent> GrabHandle;

	/** Item dragged by hand, on every machine (the grab hand on screen, the arm reaching out), or null */
	UPROPERTY(Transient, Replicated)
	TObjectPtr<AItemBase> GrabbedItem;

	/** Loops while a heavy item is dragged along the ground */
	UPROPERTY(EditDefaultsOnly, Category="Player|Grab")
	TObjectPtr<class USoundBase> HeavyDragSound;

	/** How far players hear the dragging */
	UPROPERTY(EditDefaultsOnly, Category="Player|Grab", meta = (ClampMin = 1, Units = "cm"))
	float HeavyDragSoundRadius = 2000.0f;

	/** Dragging sound on this machine */
	FMovingSound DraggingSound;

	/** Where the right hand reaches while dragging an item or pushing a cart, from the eyes along the look direction (X forward, Y right, Z up) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (Units = "cm"))
	FVector GrabHandOffset = FVector(56.0f, 14.0f, -18.0f);

	/** How far each finger joint bends while the hand holds on, in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float GrabFingerCurl = 28.0f;

	/** How far each thumb joint bends while the hand holds on, in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float GrabThumbCurl = 14.0f;

	/** How fast the right arm reaches out when a grab starts and comes back after, in full poses per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0.1))
	float GrabPoseBlendSpeed = 6.0f;

	/** How far the reaching arm is applied right now, 0 to 1 */
	float GrabPoseAlpha = 0.0f;

	/** Reaches the right arm forward while grabbing, on whichever body mesh this machine shows */
	void ApplyGrabArm(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha);

	/** True on the owning machine while right click holds a grab, so letting go releases it */
	bool bGrabInputHeld = false;

	/** How far from the eyes the dragged item is held, picked when it's grabbed */
	float GrabHoldDistance = 0.0f;

	/** Turn of the dragged item relative to the player's facing when it was grabbed */
	FQuat GrabTurnFromFacing = FQuat::Identity;

	/** Nearest the dragged item is held to the eyes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 20, Units = "cm"))
	float GrabMinHoldDistance = 70.0f;

	/** Farthest the dragged item is held from the eyes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 20, Units = "cm"))
	float GrabMaxHoldDistance = 160.0f;

	/** How far the dragged item may lag behind where it's held, such as when it's stuck behind a wall, before the hand lets go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 10, Units = "cm"))
	float GrabBreakDistance = 110.0f;

	/** Heaviest item a bare hand holds up in the air. Heavier items, and those carried in both arms, are dragged along the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "kg"))
	float GrabMaxMassKg = 15.0f;

	/** Heaviest item that can be dragged along the ground at all */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "kg"))
	float GrabDragMaxMassKg = 60.0f;

	/** Walking speed while dragging an item just over GrabMaxMassKg along the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 10, Units = "cm/s"))
	float GrabDragMoveSpeedLight = 200.0f;

	/** Walking speed while dragging an item of GrabDragMaxMassKg along the ground. Speeds in between follow the weight */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 10, Units = "cm/s"))
	float GrabDragMoveSpeedHeavy = 90.0f;

	/** How far in front of the feet a heavy item is dragged */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 30, Units = "cm"))
	float GrabDragDistance = 110.0f;

	/** How eagerly a heavy item slides towards where it is dragged: speed per cm it is off, per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0.1))
	float GrabDragPull = 5.0f;

	/** Strongest push the hand gives a heavy item, as acceleration. Ground friction takes part of it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "CentimetersPerSecondSquared"))
	float GrabDragMaxAccel = 1600.0f;

	/** How far a heavy item may lag behind where it is dragged before the hand lets go, such as when it is stuck on a rock */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 10, Units = "cm"))
	float GrabDragBreakDistance = 220.0f;

	/** Extra slack before letting go, per cm/s the player moves: a moving player's item trails a little behind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "s"))
	float GrabBreakSpeedSlack = 0.25f;

	/** How long the item must stay too far from the hand before it slips, so a bump or a quick turn does not drop it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "s"))
	float GrabBreakGraceTime = 0.4f;

	/** Most the held point reaches ahead to make up for the item trailing behind a moving player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0, Units = "cm"))
	float GrabMaxLead = 120.0f;

	/** How long the dragged item has been too far from the hand, on the server */
	float GrabTooFarTime = 0.0f;

	/** How fast a light item follows the hand. Heavier items follow slower */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0.1))
	float GrabFollowSpeed = 14.0f;

	/** Weight up to which items follow the hand at full GrabFollowSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0.01, Units = "kg"))
	float GrabLightMassKg = 1.0f;

	/** Share of GrabFollowSpeed the heaviest items still get */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Grab", meta = (ClampMin = 0.05, ClampMax = 1))
	float GrabHeavyFollowShare = 0.3f;

	/** Downed and held Space (or E) long enough: dies right away instead of waiting out the bleed-out */
	UFUNCTION(Server, Reliable) void ServerGiveUp();

	/** How long a downed player holds Space (or E) to give up and die at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0.2, Units = "s"))
	float GiveUpHoldTime = 2.0f;

	/** When this player started holding Space or E to give up, or -1 */
	double GiveUpHoldStart = -1.0;
	UFUNCTION(NetMulticast, Unreliable) void MulticastPunchHit(FVector_NetQuantize Where);

	/** Tells the punched player's machine to jerk their view along the blow and flash the screen white. Direction is where the fist was going */
	UFUNCTION(Client, Reliable) void ClientPunched(FVector_NetQuantizeNormal Direction);
	/** Server: checks what the fist met when the punch lands */
	void LandPunch();
	/** Local time this machine started the current punch, or negative */
	double PunchStart = -1.0;
	/** Server time of the last punch, to space them out */
	double LastPunchServerTime = -100.0;
	FTimerHandle PunchTimer;
	/** Hidden copy of the body holding the punch pose, read by ApplyPunchPose */
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> PunchPoseMesh;

	/** Where the right fist starts and ends on the player's own screen, from the eyes along the look: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch")
	FVector PunchFirstPersonPullBack = FVector(28.0f, 15.0f, -13.0f);

	/** Where the right fist is at full reach on the player's own screen, from the eyes along the look: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch")
	FVector PunchFirstPersonOffset = FVector(66.0f, 8.0f, -10.0f);

	/** Seconds the fist takes to shoot out on the player's own screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0.01, Units = "s"))
	float PunchFirstPersonOutTime = 0.09f;

	/** Seconds the fist stays out on the player's own screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "s"))
	float PunchFirstPersonHoldTime = 0.08f;

	/** Seconds the fist takes to come back on the player's own screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0.01, Units = "s"))
	float PunchFirstPersonBackTime = 0.25f;

	/** Bend of the four fingers' joints for the fists on the player's own screen: X the knuckle, Y the middle joint, Z the tip joint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (Units = "Degrees"))
	FVector PunchFistFingerCurl = FVector(75.0f, 90.0f, 60.0f);

	/** Bend of the thumb's outer joints for the fists on the player's own screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (Units = "Degrees"))
	float PunchFistThumbCurl = 35.0f;


	/** Seconds into the punch (after the start trim, at play rate) the fist on the player's own screen starts out */
	float PunchFirstPersonElapsed = 0.0f;

	/** Seconds the punch's motion freezes when it lands on a teammate, on everyone's screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "s"))
	float PunchHitStopTime = 0.07f;

	/** Degrees the puncher's view dips when the punch lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "Degrees"))
	float PunchCameraKick = 1.6f;

	/** How far the puncher's view lunges forward when the punch lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "cm"))
	float PunchCameraPush = 3.0f;

	/** Seconds the puncher's view takes to settle after the punch lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "s"))
	float PunchCameraKickTime = 0.25f;

	/** World time the last punch landed on a teammate on this machine, or negative */
	double PunchHitStopStart = -1.0;

	/** The punch only lowers a teammate's fear when their fear is at least this high, out of 100 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, ClampMax = 100))
	float PunchFearReliefMinFear = 70.0f;

	/** Speed the punched teammate is shoved along the blow as they go down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float PunchKnockback = 450.0f;

	/** Upward speed added to the shove so the teammate leaves the ground a little instead of sliding on it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float PunchKnockbackLift = 150.0f;

	/** Degrees the punched player's view snaps along the blow */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "Degrees"))
	float PunchedViewJerk = 9.0f;

	/** Seconds the punched player's view takes to come back from the snap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0.01, Units = "s"))
	float PunchedViewJerkTime = 0.4f;

	/** How white the punched player's screen flashes, 0 to 1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, ClampMax = 1))
	float PunchedFlashAmount = 0.55f;

	/** Seconds the punched player's white flash takes to fade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Player|Punch", meta = (ClampMin = 0, Units = "s"))
	float PunchedFlashTime = 0.3f;

	/** World time this player was last punched, on their own machine, or negative */
	double PunchedStart = -1.0;

	/** Which way the punched view snaps: X yaw (+ right), Y pitch (+ up) */
	FVector2D PunchedJerkDirection = FVector2D::ZeroVector;

	/** Seconds from the start of a punch to the fist landing: when the motion's fist is furthest out, the blow is checked and the thud plays */
	float GetPunchHitDelay() const;


	/** How long "can't use it here" stays on screen after clicking with an item in the lobby */
	UPROPERTY(EditAnywhere, Category="Player|Lobby", meta = (ClampMin = 0, Units = "s"))
	float LobbyUseHintTime = 1.5f;

	/** Local: world time of the last item click refused in the lobby, or negative */
	double LobbyUseRefusedTime = -1.0;

	/** Weight of the punch over the normal pose this frame, and how much of the legs it takes (1 standing still, 0 walking) */
	float PunchAlpha = 0.0f;
	float PunchLegAlpha = 1.0f;
	void UpdatePunch(float DeltaSeconds);
	/** Lays the punch over PoseMesh: the whole body when standing, the upper body when walking. On the first person arms only the arms */
	void ApplyPunchPose(USkeletalMeshComponent* PoseMesh, bool bFirstPerson);
	/** Local time this machine started the current knockdown, or negative */
	double KnockDownStart = -1.0;
	/** Whether this machine already turned the view round and played the get-up sound for the current knockdown */
	bool bKnockDownGetUpDone = false;
	/** Whether the first person arms were hidden for the knockdown */
	bool bKnockDownHidArms = false;
	/** The first-person arms and the parts on them that were showing when the knockdown hid them; only these come back */
	TArray<TWeakObjectPtr<USceneComponent>> KnockDownHiddenParts;
	/** Hidden copies of the body holding the fall and the get-up poses, read by ApplyKnockDownPose */
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> KnockDownPoseMesh;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> GetUpPoseMesh;
	/** Weights this frame: of the motion over the normal pose, and of the get-up over the fall */
	float KnockDownAlpha = 0.0f;
	float KnockDownGetUpAlpha = 0.0f;
	/** Seconds since the knockdown started, or negative */
	float GetKnockDownElapsed() const;
	float GetKnockDownFallLength() const;
	float GetKnockDownTotalLength() const;
	/** Server: knocks this player over */
	void StartKnockDown();
	void UpdateKnockDown(float DeltaSeconds);
	void ApplyKnockDownPose(USkeletalMeshComponent* PoseMesh);
	/** World transform of one bone of the knockdown pose, for the first person camera */
	bool GetKnockDownBoneWorld(FName Bone, FTransform& Out) const;
	USkeletalMeshComponent* MakeKnockDownPoseMesh(const TCHAR* Name);
	/** Slow movement while awaiting revival; animation may be added independently. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Movement", meta=(ClampMin="0", Units="cm/s"))
	float DownedMoveSpeed = 45.f;
	/** Looping motion laid over the upper body while a face clinger mask is on the face: both hands clawing at the face. The legs keep walking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation")
	TObjectPtr<UAnimSequenceBase> MaskClawAnimation;
	/** Bone the mask motion takes over from, with everything above it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation")
	FName MaskClawRootBone = TEXT("spine_01");
	/** Bone a held item's use motion (a crowbar swing) takes over from, with everything above it. The legs keep walking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Animation")
	FName UseAnimationRootBone = TEXT("spine_01");
	/** Full-body motion played when a teammate's hit (a shotgun or a crowbar) knocks this player over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown")
	TObjectPtr<UAnimSequenceBase> KnockDownAnimation;
	/** Full-body motion played after KnockDownAnimation to stand back up. It starts lying the other way round, so the player ends up facing back the way they fell from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown")
	TObjectPtr<UAnimSequenceBase> GetUpAnimation;
	/** Time in KnockDownAnimation the fall is over and the get-up motion takes over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float KnockDownEndTime = 3.6f;
	/** Time in GetUpAnimation the get-up starts from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float GetUpStartTime = 0.2f;
	/** Time in GetUpAnimation the player is up; the rest of the clip (arms spreading out) is skipped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float GetUpEndTime = 1.8f;
	/** How long the fall motion takes over from the normal pose */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float KnockDownBlendInTime = 0.15f;
	/** How long the fall motion fades into the get-up motion */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float KnockDownCrossFadeTime = 0.4f;
	/** How long the get-up motion fades back into the normal pose. The player can move again once it starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="s"))
	float KnockDownBlendOutTime = 0.4f;
	/** Punch thrown by a left click with empty hands. It only hurts other players, never monsters */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch")
	TObjectPtr<UAnimSequenceBase> PunchAnimation;
	/** Time in PunchAnimation the punch starts from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchStartTime = 0.27f;
	/** Time in PunchAnimation the fist is furthest out and the blow lands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchHitTime = 1.07f;
	/** Time in PunchAnimation the punch is over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchEndTime = 1.73f;
	/** How fast the punch motion plays */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0.1))
	float PunchPlayRate = 1.4f;
	/** Shortest time between two punches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchInterval = 1.0f;
	/** Health a punch takes from the teammate it hits. It also knocks them over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0))
	float PunchDamage = 10.0f;
	/** Fear a punch knocks out of the teammate it hits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0))
	float PunchFearRelief = 10.0f;
	/** How far in front of the eyes a punch reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="cm"))
	float PunchReach = 150.0f;
	/** Thickness of the punch check */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="cm"))
	float PunchHitRadius = 25.0f;
	/** How long the punch takes over from the normal pose, and gives it back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchBlendInTime = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="s"))
	float PunchBlendOutTime = 0.3f;
	/** Below this speed the whole body punches; above it the legs keep walking and only the upper body punches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0, Units="cm/s"))
	float PunchStillSpeed = 40.0f;
	/** How long the legs take to switch between punching and walking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch", meta=(ClampMin=0.01, Units="s"))
	float PunchLegBlendTime = 0.25f;
	/** Whoosh of a punch, and the thud when it lands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch")
	TObjectPtr<USoundBase> PunchSwingSound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Punch")
	TObjectPtr<USoundBase> PunchHitSound;

	/** Groan when a teammate's hit knocks this player over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown")
	TObjectPtr<USoundBase> KnockDownSound;
	/** Effort sound as the player gets back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown")
	TObjectPtr<USoundBase> GetUpSound;
	/** How far the knockdown sounds carry */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Player|Knockdown", meta=(ClampMin=0, Units="cm"))
	float KnockDownSoundRadius = 2500.0f;
	/** How far the arms swing down from the shoulders on top of the mask motion, whose hands grip above the head, so they come down to the face */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(Units="deg"))
	float MaskClawShoulderDrop = 40.0f;
	/** How much further the elbows bend on top of the mask motion */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(Units="deg"))
	float MaskClawElbowBend = 40.0f;
	/** Most the wrists turn the fingertips toward the face on top of the mask motion */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(ClampMin="0", ClampMax="90", Units="deg"))
	float MaskClawWristTurn = 30.0f;
	/** How far the elbows flex back and forth as the hands claw at the mask */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(ClampMin="0", Units="deg"))
	float MaskClawScratch = 8.0f;
	/** How many times a second the hands claw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(ClampMin="0", Units="Hz"))
	float MaskClawScratchRate = 2.5f;
	/** How long the upper body takes to blend into the mask motion and back out of it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Animation", meta=(ClampMin="0.01", Units="s"))
	float MaskClawBlendTime = 0.3f;
	/** How fast the puller slides into place face to face with the victim when the pull starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="1", Units="cm/s"))
	float MaskPullStepSpeed = 350.0f;
	/** How quickly the puller's view, and the victim's, turn to face each other during the pull */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0"))
	float MaskPullTurnSpeed = 8.0f;
	/** How far the puller leans back at the height of each yank, in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", ClampMax="45", Units="deg"))
	float MaskPullLeanBack = 10.0f;
	/** How far the fingers turn in from the reach towards the mask to wrap round its edges, as a share of the reach direction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", ClampMax="2"))
	float MaskPullFingerWrap = 0.0f;
	/** How far the player having the mask pulled lifts their head, chin up, from the neck */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", ClampMax="60", Units="deg"))
	float MaskPulledHeadLift = 22.0f;
	/** Bend of each thumb joint while gripping. The thumb stays on the mask's front while the four fingers curl in behind it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="-30", ClampMax="90", Units="deg"))
	float MaskPullThumbCurl = 0.0f;
	/** Turn of each thumb's root joint in its own space. The default spreads the thumb up away from the fingers, so it shows above the mask's side */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FRotator MaskPullThumbRootRight = FRotator(0.0f, 35.0f, 0.0f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FRotator MaskPullThumbRootLeft = FRotator(0.0f, 35.0f, 0.0f);
	/** Extra turn of each hand in its own bone space on top of the grip (fingers forward, palms facing each other). Zero normally */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FRotator MaskPullHandRotationRight = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FRotator MaskPullHandRotationLeft = FRotator::ZeroRotator;
	/** Points the elbows bend toward while gripping, from the eyes along the look direction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FVector MaskPullElbowHintRight = FVector(-10.0f, 50.0f, -55.0f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FVector MaskPullElbowHintLeft = FVector(-10.0f, -50.0f, -55.0f);
	/** Bend of the four fingers (not the thumb) while gripping, per joint: X the knuckle, Y the middle joint, Z the tip, in degrees.
	 *  The knuckle hooks them round the mask's side edge and the rest curl in behind the mask, out of sight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull")
	FVector MaskPullFingerJointCurl = FVector(38.0f, 28.0f, 12.0f);
	/** How much further every finger joint bends at the height of each yank */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", ClampMax="45", Units="deg"))
	float MaskPullYankTighten = 6.0f;
	/** First person: how far the hands are drawn back towards the body, so the elbows bend */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", Units="cm"))
	float MaskPullArmPullBack = 0.0f;
	/** Once it comes off: how long the hands fly back with it, and how far */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0.05", Units="s"))
	float MaskPullRipTime = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0", Units="cm"))
	float MaskPullRipDistance = 45.0f;
	/** Letting go before it comes off: how long the hands take to drop back to the sides */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mask|Pull", meta=(ClampMin="0.05", Units="s"))
	float MaskPullLetGoTime = 0.3f;
	/** Looping in-place crawl the body plays instead of its animation blueprint while downed. Paused while not moving */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Animation")
	TObjectPtr<UAnimSequenceBase> DownedCrawlAnimation;
	/** Ground speed at which the crawl animation plays at its normal rate; faster or slower movement scales the rate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Animation", meta=(ClampMin="1", Units="cm/s"))
	float DownedCrawlAnimationSpeed = 45.f;
	/** Highest rate the crawl animation plays at, however fast the body moves */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Animation", meta=(ClampMin="0.1", Units="x"))
	float DownedCrawlMaxPlayRate = 2.f;
	/** Crooked bar counting down a monster carrying this player off. Made here, not on the controller, because the game modes use different controller classes */
	UPROPERTY(Transient) TObjectPtr<class UCarriedBarWidget> CarriedBar;

	/** How far the eyes drop while downed, so the view follows the crawling body's head toward the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Animation", meta=(ClampMin="0", Units="cm"))
	float DownedCameraDrop = 100.f;
	/** Time the view takes to drop when downed, and to rise back when revived */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Animation", meta=(ClampMin="0", Units="s"))
	float DownedCameraBlendTime = 0.4f;
	/** How far the view has dropped right now, 0 (standing) to 1 (crawling) */
	float DownedCameraAlpha = 0.f;
	/** First person camera placement on the head bone while standing */
	FVector CameraBaseRelativeLocation = FVector::ZeroVector;
	/** Whether the body is currently playing the crawl instead of its animation blueprint */
	bool bPlayingCrawl = false;
	/** Whether the dead body has gone limp under physics; the crawl is not played again */
	bool bRagdolled = false;
	/** Switches the body between the crawl and its animation blueprint to match the downed state, and paces the crawl to the movement. Cosmetic, on every machine */
	void UpdateDownedAnimation();

	/** One heartbeat, heard only by the downed player, faster and faster as the time to be revived runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound")
	TObjectPtr<class USoundBase> HeartbeatSound;
	/** Time between heartbeats just after going down, and as the time to be revived runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound", meta=(ClampMin="0.2", Units="s"))
	float HeartbeatSlowInterval = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound", meta=(ClampMin="0.2", Units="s"))
	float HeartbeatFastInterval = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound", meta=(ClampMin="0"))
	float HeartbeatVolume = 0.9f;
	/** Drags heard while a downed player crawls, taking turns */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound")
	TArray<TObjectPtr<class USoundBase>> CrawlSounds;
	/** Time between drags when the crawl plays at normal speed. Shorter when crawling faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound", meta=(ClampMin="0.2", Units="s"))
	float CrawlSoundInterval = 1.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound", meta=(ClampMin="1", Units="cm"))
	float CrawlSoundRadius = 1200.f;
	/** Played where the player gets up when revived */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Sound")
	TObjectPtr<class USoundBase> ReviveSound;
	/** Played to the player alone when they escape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Sound")
	TObjectPtr<class USoundBase> EscapeSound;
	/** Local times of the next heartbeat and drag, which drag comes next, and the downed state the sounds last saw */
	float NextHeartbeatTime = 0.f;
	float NextCrawlSoundTime = 0.f;
	int32 NextCrawlSound = 0;
	bool bSoundWasDowned = false;
	/** Heartbeat and crawling while downed. Every machine; the heartbeat only on the downed player's own */
	void UpdateDownedSounds();
	/** Local time of the last heartbeat, which pulses the downed darkness in a little */
	float LastHeartbeatTime = -100.f;

	/** Radius of the clear middle of the view just after going down, as a share of half the screen diagonal (1 reaches the corners) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Screen", meta=(ClampMin="0", ClampMax="1.5"))
	float DownedClearRadius = 0.85f;
	/** Width of the soft band between the clear middle and full black, as a share of half the screen diagonal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Screen", meta=(ClampMin="0.01", ClampMax="1.5"))
	float DownedDarknessFeather = 0.55f;
	/** Share of the time to be revived after which the middle of the view starts going black as well, so it is fully black when the time runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Screen", meta=(ClampMin="0", ClampMax="1"))
	float DownedCenterDarkenStart = 0.8f;
	/** How much each heartbeat pulls the darkness in, as a share of the clear radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Screen", meta=(ClampMin="0", ClampMax="0.5"))
	float DownedHeartbeatPulse = 0.06f;
	/** Overlay that closes the view in while downed. Created on the downed player's own machine */
	UPROPERTY(Transient)
	TObjectPtr<class UDownedDarknessWidget> DownedDarkness;
	/** Closes the view in from the edges as the time to be revived runs out, black at the end. Local player only */
	void UpdateDownedDarkness();

	/** How far left or right of the generator the view may turn while repairing it. 60 lets the view sweep 120 degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator", meta=(ClampMin="0", ClampMax="180", Units="deg"))
	float RepairViewHalfAngle = 60.f;
	/** If true, this machine has narrowed the view for a repair */
	bool bRepairViewLimited = false;
	/** Way the repair spot faces, which the narrowed view is centred on. Set once the repair has put us on the spot */
	float RepairViewYaw = 0.f;
	/** If true, RepairViewYaw is set for the repair in progress */
	bool bRepairViewYawKnown = false;
	/** Local: centres the narrowed view on Yaw, the way the repair spot faces */
	void SetRepairViewCentre(float Yaw);
	/** Furthest the head turns left or right of the body while repairing; the body itself stays facing the generator */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator", meta=(ClampMin="0", ClampMax="90", Units="deg"))
	float RepairHeadMaxYaw = 70.f;
	/** How far the view has turned from the body while repairing, for other machines to turn the head by. Sent by the server */
	UPROPERTY(Replicated) float RepairHeadYaw = 0.f;
	/** How far the head is turned from the body while repairing: from the controller where there is one, else from the server */
	float GetRepairHeadYaw() const;
	/** If true, the repair has stopped the body turning with the view */
	bool bRepairLocksYaw = false;
	/** Whether the body turned with the view before the repair stopped it */
	bool bYawBeforeRepair = true;
	/** Narrows the view to the front while this player repairs a generator, and frees it again after. Only on the player's own machine */
	void UpdateRepairViewLimit();
	/** Initial vertical jump speed, applied to the movement component on spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement|Jump", meta=(ClampMin="1", Units="cm/s"))
	float JumpLaunchSpeed = 420.f;
	UFUNCTION() void OnRep_Downed();

	/** Monster holding this player in an execution. Replicated so the victim's own machine can lock its view on the monster */
	UPROPERTY(ReplicatedUsing=OnRep_Executor) TObjectPtr<AActor> Executor;
	/** Face clinger on this player's face. Replicated so the owner's movement prediction slows down too */
	UPROPERTY(Replicated) TObjectPtr<AActor> ClingingMask;

	/** Locks or unlocks input on the victim's own machine */
	UFUNCTION() void OnRep_Executor();

	/** Monster that last held this player, so its face light can be turned off once it lets go */
	TWeakObjectPtr<AActor> LastExecutor;
	// 체력 컴포넌트의 OnDeath에 연결합니다. 서버에서만 상태를 바꿉니다.
	UFUNCTION() void HandleHealthDepleted();
	void DownOnServer();

	// 부활 시 회복하는 최대 체력 비율입니다. 0.5 = 절반.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0.01, ClampMax = 1))
	float ReviveHealthFraction = 0.5f;

	// 관전 대상을 바꿀 때 카메라가 넘어가는 시간입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float SpectateBlendTime = 0.3f;

	/** How often the owning player sends their exact view direction up, so spectators see the same view including tilt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 1, ClampMax = 60, Units = "Hz"))
	float SpectateViewSendRate = 30.0f;

	/** How quickly a spectator's camera catches up with the direction the watched player looks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 1))
	float SpectateViewFollowSpeed = 25.0f;

	/** The owning player's view direction including roll, for spectators on other machines. Zero until first sent */
	UPROPERTY(Replicated) FRotator ReplicatedViewRotation = FRotator::ZeroRotator;

	/** Owner to server: the owning player's current view direction */
	UFUNCTION(Server, Unreliable) void ServerSetViewRotation(FRotator View);

	/** Owner: when the view direction was last sent up, and what was sent */
	float LastViewSendTime = -1.0f;
	FRotator LastSentViewRotation = FRotator::ZeroRotator;

	/** Owner: sends the view direction up for spectators when it has changed */
	void SendViewRotation();

	/** Spectator: the direction the watched player's camera is drawn with on this machine */
	FRotator SpectatedViewRotation = FRotator::ZeroRotator;
	bool bSpectatedViewKnown = false;

	/** Spectator: true for a tick in which this machine worked out the execution view itself, so the sent view isn't used over it */
	bool bExecutionViewDrivenHere = false;

	/** Whether a screen on this machine looked through these eyes last tick */
	bool bWasViewedHere = false;

	/** The view direction this machine draws these eyes with: the player's own control rotation, or the spectated view */
	FRotator GetDrivenView() const;

	/** Turns these eyes on this machine: the player's own control rotation, or the camera of someone spectating them */
	void SetDrivenView(const FRotator& View);

	// 기절·부활 시 모든 컴퓨터에서 호출합니다. 쓰러지는 자세나 효과는 블루프린트에서 구현합니다.
	UFUNCTION(BlueprintImplementableEvent, Category="Downed") void OnDownedChanged(bool bNewDowned);

	// 로컬 전용입니다. 복제하지 않습니다.
	TWeakObjectPtr<ADimhallowCharacter> SpectateTarget;
	bool CanBeSpectated() const;
	// 관전 대상이 사라졌거나 쓰러졌으면 다음 동료로 바꾸고, 기절 상태가 아니면 내 시점으로 돌아옵니다.
	void RefreshSpectateView();
	void CycleSpectateTarget(int32 Step);

	UPROPERTY(Replicated) TObjectPtr<AGeneratorActor> RepairGenerator;
	/** RepairGenerator for everyone: the pose is drawn on every machine, the skill checks stay the owner's */
	UPROPERTY(Replicated) TObjectPtr<AGeneratorActor> RepairPoseGenerator;
	UPROPERTY(Replicated) FRepairSkillCheck SkillCheck;
	/** Puts the owner's view at the repair spot, facing the generator, so the server's move doesn't snap it back */
	UFUNCTION(Client, Reliable) void ClientFaceRepairSpot(FVector Location, FRotator Facing);
	double NextSkillCheckTime = 0;
	int32 LastSubmittedSkillId = INDEX_NONE;
	UFUNCTION(Server, Reliable) void ServerStopRepair();
	UFUNCTION(Server, Reliable) void ServerSubmitSkillCheck(int32 CheckId, double InputServerTime);
	void ResolveSkillCheck(int32 Result);
	// 언리얼 기본 거리 단위는 cm입니다. 250 = 2.5m.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction",
		meta = (ClampMin = "0.0"))
	float InteractionDistance = 250.0f;

	/** Post process material that draws an outline around the item the player can pick up. Reads the custom stencil */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Interaction|Outline")
	TSoftObjectPtr<UMaterialInterface> ItemOutlineMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Items/Materials/PP_ItemOutline.PP_ItemOutline")));

	/** Colour of the outline around the item the player can pick up. Alpha fades it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interaction|Outline")
	FLinearColor ItemOutlineColor = FLinearColor::White;

	/** Width of the outline around the item the player can pick up, in screen pixels */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interaction|Outline", meta = (ClampMin = 0.5, ClampMax = 10))
	float ItemOutlineThickness = 2.0f;

	/** Custom stencil value the outline material looks for. Must match the material */
	static constexpr int32 ItemOutlineStencil = 1;

	/** Local copy of the outline material on this player's camera, so its colour and width follow the settings above */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ItemOutlineInstance;

	// 슬롯 데이터와 선택·버리기 요청은 인벤토리 컴포넌트가 서버 권한으로 처리합니다.
	// 캐릭터는 입력 연결과 손에 든 아이템 외형만 담당합니다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UInventoryComponent> Inventory;

	/** Hidden sanity: drops at frightening sights and in the dark, comes back in light, by music and from a sedative */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fear")
	TObjectPtr<class UFearComponent> Fear;

	/** Fear symptom: says again, out loud, a sentence the player said earlier. Only the others hear it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fear")
	TObjectPtr<class UVoiceMimicComponent> VoiceMimic;

	/** Fear symptoms other than the voice mimic: hallucinations, screams, walking off the wrong way, teammates seen as monsters */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fear")
	TObjectPtr<class UFearSymptomComponent> FearSymptoms;

	/** Builds the navmesh around the player while the game runs, so monsters can be placed and move near players. Tile radii are set on the component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Navigation")
	TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	// 인벤토리가 바뀌면 손에 든 아이템 외형을 바로 맞춥니다.
	UFUNCTION()
	void HandleInventoryChanged();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> LocalHeldMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> ThirdPersonHeldMesh;

	/** The held item's moving part, such as the shotgun's barrels, in the owner's view */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> LocalHeldPartMesh;

	/** The held item's moving part as other players see it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> ThirdPersonHeldPartMesh;

	/** The held item's second moving part, such as the music box's drum, in the owner's view */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> LocalHeldPart2Mesh;

	/** The held item's second moving part as other players see it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> ThirdPersonHeldPart2Mesh;

	/** Shells carried to the chambers during a shotgun reload, in the owner's view */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TArray<TObjectPtr<UStaticMeshComponent>> LocalReloadShells;

	/** Shells carried to the chambers during a shotgun reload, as other players see them */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TArray<TObjectPtr<UStaticMeshComponent>> ThirdPersonReloadShells;

	/** Old shells flying out of the opened shotgun, in the owner's view */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TArray<TObjectPtr<UStaticMeshComponent>> LocalEjectShells;

	/** Old shells flying out of the opened shotgun, as other players see them */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TArray<TObjectPtr<UStaticMeshComponent>> ThirdPersonEjectShells;

	/** Rest placement of each held moving part, relative to its held mesh */
	FTransform LocalHeldPartBase;
	FTransform ThirdPersonHeldPartBase;
	FTransform LocalHeldPart2Base;
	FTransform ThirdPersonHeldPart2Base;

	/** How far the equipped shotgun's reload has played, from 0 to 1, or negative while not reloading */
	float ReloadProgress = -1.0f;

	/** One hand of an item's hold animation, relative to the item's aim line starting at the right hand */
	struct FHoldPoseHand
	{
		/** Hand bone placement */
		FTransform Hand;
		/** Elbow position */
		FVector Elbow = FVector::ZeroVector;
		/** Local rotation of each finger and thumb joint */
		TMap<FName, FQuat> Fingers;
	};

	/** Hands of the held item's hold animation. Built when the held item changes */
	FHoldPoseHand HoldPoseRight;
	FHoldPoseHand HoldPoseLeft;

	/** Item class the hold pose was built for, and whether it has one */
	TSubclassOf<AItemBase> HoldPoseItemClass;
	bool bHasHoldPose = false;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FName ThirdPersonHeldItemSocket = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FTransform ThirdPersonHeldItemOffset = FTransform::Identity;

public:
	/** Development only: extra third-person grip shift added to every item, to try values without rebuilding (TestGripShift) */
	FVector DebugThirdPersonGripShift = FVector::ZeroVector;
protected:

	// 1인칭 팔의 오른손 본/소켓에 장착합니다. 없으면 카메라 오른쪽 아래에 표시합니다.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FName HeldItemSocket = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FTransform HeldItemOffset = FTransform::Identity;

	/** Hand position while holding an item, from the eyes (camera) along the look direction: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldHandOffset = FVector(44.0f, 20.0f, -11.0f);

	/** Point the elbow bends toward while holding an item, from the eyes along the look direction */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldElbowHint = FVector(-6.0f, 45.0f, -67.0f);

	/** Running bare-handed, how far each first-person arm is swung out to the side, so the hands don't meet in the middle of the view */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float BareHandRunSpreadYaw = 12.0f;

	/** Running bare-handed, how far each first-person arm is also tilted out from the body */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float BareHandRunSpreadRoll = 8.0f;

	/** Speed at which the bare-handed arms start to spread out; walking is left as it is */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, Units = "cm/s"))
	float BareHandSpreadStartSpeed = 350.0f;

	/** Speed at which the bare-handed arms are spread out fully */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, Units = "cm/s"))
	float BareHandSpreadFullSpeed = 550.0f;

	/** Hand rotation while holding an item, relative to the look direction. Zero points the hand bone's X axis where the player looks */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose")
	FRotator HeldHandRotation = FRotator(0.0f, 180.0f, 0.0f);

	/**
	 *  Where the held item sits relative to the hand while holding it, along the look direction: X forward, Y right, Z up.
	 *  The item always points where the player looks, whatever the hand rotation
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldItemGripOffset = FVector(12.0f, -5.0f, 0.0f);

	/** How far each finger joint bends toward the palm. Used by the left hand on two-handed items; the right hand takes the item's own setting */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float HeldFingerCurl = 35.0f;

	/** How far each thumb joint bends. Used by the left hand on two-handed items; the right hand takes the item's own setting */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float HeldThumbCurl = 15.0f;

	/** Right hand position while holding a two-handed item, from the eyes along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandRightOffset = FVector(16.0f, 17.0f, -15.0f);

	/** Left hand position supporting a two-handed item, from the eyes along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandLeftOffset = FVector(46.0f, 8.0f, -14.0f);

	/** Left hand bone placement relative to the item's support point, along the look direction. Used when the item names one */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandSupportOffset = FVector(-2.0f, 1.0f, -1.0f);

	/** How far the left arm may stretch past its length to reach a two-handed item's support point. The upper arm is out of view in first person */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (ClampMin = 1, ClampMax = 1.5))
	float TwoHandLeftMaxStretch = 1.2f;

	/** Point the left elbow bends toward while supporting a two-handed item. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandLeftElbowHint = FVector(4.0f, -40.0f, -67.0f);

	/** Left hand rotation relative to the look direction. The default cups the item from below, fingers wrapping up its left side */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands")
	FRotator TwoHandLeftRotation = FRotator(20.0f, 90.0f, 0.0f);

	/** Where a two-handed item sits relative to the right hand, along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandGripOffset = FVector(12.0f, -5.0f, 0.0f);

	/** Spine bones the third person body bends at to look up and down, from the hips up */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Third Person")
	TArray<FName> LookBendSpineBones = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") };

	/** How far the third person body bends up or down to follow the view */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Third Person", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float LookBendMaxPitch = 70.0f;

	/** How much closer to the body the third person hands hold an item than the first person ones, which are drawn smaller to fit the view */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Third Person", meta = (ClampMin = 0.1, ClampMax = 1.5))
	float ThirdPersonHoldScale = 0.6f;

	/** Moves the third person hands from there, from the eyes along the look direction: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Third Person", meta = (Units = "cm"))
	FVector ThirdPersonHoldShift = FVector(4.0f, 0.0f, -22.0f);

	/** How far the held gun tips up when it fires */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Recoil", meta = (Units = "deg"))
	float RecoilPitch = 9.0f;

	/** How far the held gun jumps back toward the holder when it fires */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Recoil", meta = (ClampMin = 0, Units = "cm"))
	float RecoilKickBack = 5.0f;

	/** Time the recoil takes to reach its peak */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Recoil", meta = (ClampMin = 0.01, Units = "s"))
	float RecoilRiseTime = 0.04f;

	/** Time the gun takes to settle back after the peak */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Recoil", meta = (ClampMin = 0.01, Units = "s"))
	float RecoilRecoverTime = 0.3f;

	/** World time of the last recoil kick */
	double LastRecoilTime = -1000.0;

	/** How far the gun tips up at the start of a shotgun reload, before the barrels drop */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "deg"))
	float ReloadLiftPitch = 8.0f;

	/** Gun tilt while the barrels hang open, so the chambers face the eyes */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "deg"))
	float ReloadOpenPitch = -10.0f;

	/** How far the gun moves toward the middle of the view while its barrels hang open, so the left hand can reach the chambers */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "cm"))
	FVector ReloadGunShift = FVector(8.0f, -8.0f, -6.0f);

	/** Upward flick of the gun that snaps the barrels shut */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "deg"))
	float ReloadCloseKick = 14.0f;

	/** Where the left hand goes to fetch the shells, from the eyes along the look direction */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "cm"))
	FVector ReloadPocketOffset = FVector(20.0f, -20.0f, -60.0f);

	/**
	 *  Left hand bone placement on the open barrels with the shells pushed home, in the barrel part's space.
	 *  The hand holds both shells at the chamber spacing, so they slide straight into the bores
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload")
	FTransform ReloadHandOnBarrels = FTransform(FRotator(30.0f, 90.0f, -90.0f), FVector(-5.5f, -7.5f, 4.4f));

	/** How far behind the chambers the left hand holds the shells before pushing them in */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (ClampMin = 0, Units = "cm"))
	float ReloadShellPull = 6.0f;

	/** How far the left fingers close around the two shells */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (ClampMin = -30, ClampMax = 90, Units = "deg"))
	float ReloadHandFingerCurl = 43.0f;

	/** How far the left thumb bends over the two shells */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float ReloadHandThumbCurl = 26.0f;

	/** Speed the old shells leave the chambers when the barrels drop open, from the eyes along the look direction: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "cm/s"))
	FVector ShellEjectVelocity = FVector(-50.0f, 35.0f, 130.0f);

	/** How fast the ejected shells tumble */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Reload", meta = (Units = "deg/s"))
	float ShellEjectSpin = 900.0f;

	/** Keeps the held item in the palm and pointing forward while the arm holds it, gripped where the item says. */
	void UpdateHeldItemGrip(UStaticMeshComponent* HeldMeshComponent, const FTransform& ItemOffset, TSubclassOf<AItemBase> ItemClass) const;

	/** Turn of the right hand around the palm that the item asks for, faded out while holding with both hands. */
	FQuat GetHeldHandTurn(TSubclassOf<AItemBase> ItemClass) const;

	/** Right hand rotation relative to the look direction while holding the item: from its hold animation, or the code pose */
	FQuat GetHeldHandRotation(TSubclassOf<AItemBase> ItemClass) const;

	/** Reads the hands of the item's hold animation relative to its aim line */
	void BuildHoldPose(TSubclassOf<AItemBase> ItemClass);

	/** Where the right hand holds the item while it has a hold pose, as the item's aim line from the eyes along the look direction */
	FTransform GetHoldPoseAim(const AItemBase* Defaults) const;

	/** How fast the arm moves into the hold pose and back, in full poses per second. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0.1, Units = "x"))
	float HoldPoseBlendSpeed = 5.0f;

	/** How far the hold pose is applied right now, 0 (arm swings freely) to 1 (holding forward). */
	float HoldPoseAlpha = 0.0f;

	/** How fast the repair pose blends in and out, in full blends per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0.1))
	float RepairPoseBlendSpeed = 4.0f;

	/** How far other players see the repairer lean over the engine */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, ClampMax = 60, Units = "Degrees"))
	float RepairLean = 22.0f;

	/** How far the hands work back and forth on the engine while repairing, and how many times a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairHandRub = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0))
	float RepairRubRate = 1.3f;

	/** On a failed skill check the hands snap back off the engine this far, for this long, and the view jolts up this much */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairFlinchPull = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0.05, Units = "s"))
	float RepairFlinchTime = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "Degrees"))
	float RepairFlinchKick = 2.0f;

	/** Each hand's turn for an arm pointing straight ahead with a straight wrist. The hand is then turned along the forearm, so the wrist stays straight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose")
	FRotator RepairHandRotationRight = FRotator(0.0f, 180.0f, 90.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose")
	FRotator RepairHandRotationLeft = FRotator(0.0f, 0.0f, -90.0f);

	/** Where each shoulder sits from the eyes (X forward, Y right, Z up); the hand is turned along the line from it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose")
	FVector RepairShoulderOffset = FVector(-8.0f, 18.0f, -22.0f);

	/** How far the wrists bend the hands down onto the engine */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = -60, ClampMax = 60, Units = "Degrees"))
	float RepairWristDrop = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose")
	FVector RepairElbowHintRight = FVector(-6.0f, 45.0f, -67.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose")
	FVector RepairElbowHintLeft = FVector(-6.0f, -45.0f, -67.0f);

	/** The hands take turns working inside the engine: one reaches in and twists like turning a wrench while the other holds the rim.
	 *  One full turn of both hands takes this long */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0.5, Units = "s"))
	float RepairWorkCycle = 2.2f;

	/** How far the working hand reaches past the rim into the engine, and how far down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairReachIn = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairReachDown = 6.0f;

	/** Each time a hand reaches in it works at a different spot along the engine, up to this far either side of where it rests.
	 *  Both hands also drift slowly sideways along the rim by RepairSway */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairSlide = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairSway = 6.0f;

	/** How far the arms move forward and back while working, and how many times a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairPushPull = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0))
	float RepairPushPullRate = 0.7f;

	/** First person: how far both hands are drawn back towards the body, so the elbows bend a little instead of the arms locking straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, Units = "cm"))
	float RepairArmPullBack = 14.0f;

	/** The fingers open and close: the working hand from open to a fist, the holding hand tightening and easing its grip.
	 *  Finger bend when open and when closed, and how many grips a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "Degrees"))
	float RepairFingerOpen = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "Degrees"))
	float RepairFingerClosed = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator|Pose", meta = (ClampMin = 0))
	float RepairGripRate = 1.6f;

	/** Blend of the repair pose, the held item being hidden for it, and the view jolt of a failure already applied */
	float RepairPoseAlpha = 0.0f;
	bool bRepairHidesItem = false;
	double RepairFlinchSeen = -1.0;
	float RepairKickApplied = 0.0f;

	/** Puts both hands on the generator. Called from ApplyBodyPose */
	void ApplyRepairArms(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha);

	/** Blends the repair pose and jolts the owner's view on a failure */
	void UpdateRepairPose(float DeltaSeconds);
	/** How far the left hand supports a two-handed item right now, 0 to 1. */
	float TwoHandAlpha = 0.0f;
	/** Bone-finalized callbacks on the body and first-person meshes that apply the code poses. */
	FDelegateHandle BodyHoldPoseHandle, ArmsHoldPoseHandle;
	/**
	 *  Applies the held-item pose once the mesh's animation has finished for the frame.
	 *  Only the mesh this machine actually shows is posed: the first-person arms for the own player, the body for others
	 */
	void ApplyBodyPose(USkeletalMeshComponent* PoseMesh);

	/** Hidden copy of the body playing MaskClawAnimation, read by ApplyMaskClawPose. Made on first use, never on a dedicated server */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> MaskClawPoseMesh;

	/** How much of the upper body follows the mask motion, 0 to 1 */
	float MaskClawAlpha = 0.0f;

	/** Whether the held item was last drawn hidden for a mask on the face, so the hands are refreshed when that changes */
	bool bMaskEmptiedHands = false;

	/** Blends the mask motion in while a mask is on the face and out once it's gone */
	void UpdateMaskClaw(float DeltaSeconds);

	/** Lays the mask motion over the third-person body's upper body. Called last from ApplyBodyPose */
	void ApplyMaskClawPose(USkeletalMeshComponent* PoseMesh);

	/** Hidden copy of the body showing the held item's use motion (a crowbar swing), read by ApplyUseAnimationPose. Made on first use, never on a dedicated server */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> UseAnimPoseMesh;

	/** How much of the upper body follows the held item's use motion this frame, 0 to 1 */
	float UseAnimAlpha = 0.0f;

	/** Moves the hidden copy to the point of the held item's use motion shown this frame */
	void UpdateUseAnimation();

	/** Lays the held item's use motion over the third-person body's upper body. The right hand's fingers keep gripping the item */
	void ApplyUseAnimationPose(USkeletalMeshComponent* PoseMesh);

	/** Hidden copy of the body playing ShoulderCarryAnimation, read by ApplyShoulderCarryPose. Made on first use, never on a dedicated server */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> ShoulderCarryPoseMesh;

	/** How much of the upper body follows the shoulder carry motion, 0 to 1 */
	float ShoulderCarryAlpha = 0.0f;

	/** Blends the shoulder carry motion in while something rides on the shoulder and keeps its hidden copy playing */
	void UpdateShoulderCarry(float DeltaSeconds);

	/** Lays the shoulder carry motion over the body (the whole upper body) or the first-person arms (the arms only, so the camera stays still),
	 *  then puts a shoulder-carried item on the shoulder */
	void ApplyShoulderCarryPose(USkeletalMeshComponent* PoseMesh);

	/** Seat on the shoulder in world space, taken between ShoulderSeatBone and ShoulderSeatNeckBone of the given body */
	FVector GetShoulderSeat(const USkeletalMeshComponent* Body) const;

	/** Downed teammate riding on this player's shoulder, or null */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> CarriedTeammate;

	/** Teammate this downed player rides on, or null */
	UPROPERTY(ReplicatedUsing=OnRep_ShoulderCarrier)
	TObjectPtr<ADimhallowCharacter> ShoulderCarrier;

	/** Lets the carried body pass through the carrier, stops the crawl and hides the first-person arms while carried */
	UFUNCTION()
	void OnRep_ShoulderCarrier();

	/** Whether the controller turned this pawn before it was lifted onto a shoulder */
	bool bYawBeforeShoulder = true;

	/** Keeps the carried teammate on the shoulder (every machine). The server sets them down once either of us can't go on */
	void UpdateCarriedTeammate();

	/** Lifts (or with nullptr sets down) a downed teammate */
	UFUNCTION(Server, Reliable)
	void ServerSetCarriedTeammate(ADimhallowCharacter* Teammate);

	/** Local: when E started being held on a downed teammate, or negative */
	double CarryHoldStart = -1.0;

	/** Local: the downed teammate E is held on */
	TWeakObjectPtr<ADimhallowCharacter> CarryHoldTarget;

	/** Downed teammate within reach, roughly in view, that this player could lift, or nullptr. Local */
	ADimhallowCharacter* FindCarryableTeammate() const;

	/** Face clinger this character is pulling off a teammate, on every machine, refreshed every tick */
	TWeakObjectPtr<class AFaceClingerMonster> PulledMask;

	/** How much the hands are on the mask, 0 to 1: reaching out at the start, gone again after it comes off or is let go */
	float MaskPullAlpha = 0.0f;

	/** How far the upper body leans back right now for the yanks, in degrees */
	float MaskPullLean = 0.0f;

	/** Teammate whose body this character's capsule passes through while pulling the mask off them */
	TWeakObjectPtr<ADimhallowCharacter> MaskPullIgnoredVictim;

	/** The camera's own first-person scale, kept while pulling a mask turns it off so the fingers can go behind the mask. Negative until read */
	float DefaultFirstPersonScale = -1.0f;
	float DefaultFirstPersonFieldOfView = 70.0f;

	/** How far this player's bent-over clawing body has been straightened by a teammate pulling the mask, 0 to 1 */
	float MaskPulledUpright = 0.0f;

	/** Where the hands last gripped (left, right) and how far the pull had got, for the hands flying back when it ends */
	FVector MaskPullLastGrip[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** The mask's front and across directions in the world when last seen, which the hands are turned by */
	FVector MaskPullLastAxes[2] = { FVector::YAxisVector, FVector::XAxisVector };
	float MaskPullLastProgress = 0.0f;

	/** World time the last pull ended on this machine, and whether the mask came off then rather than being let go */
	float MaskPullEndTime = -100.0f;
	bool bMaskPullRipped = false;

	/** True while a teammate is pulling the mask off this player's face, or while this player pulls one off someone */
	bool IsHeldByMaskPull() const;

	/** Follows the pull: finds the mask being pulled, steps the puller into place, turns both to face each other and blends the hands */
	void UpdateMaskPull(float DeltaSeconds);

	/** Puts both hands on the mask's edges, or flings them back once it ends. Called from ApplyBodyPose */
	void ApplyMaskPullArms(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha);

	/** Hand bone rotation, in PoseMesh's look space, that points the fingers along FingerWant and turns the palm toward PalmToward. False if the hand bones are missing */
	static bool MakeGripRotation(const USkeletalMeshComponent* PoseMesh, bool bLeft, const FVector& FingerWant, const FVector& PalmToward, FQuat& OutRotation);
	/** Whether the equipped item is held with both hands. */
	bool IsHoldingTwoHanded() const;

	UPROPERTY(Transient)
	TSubclassOf<AItemBase> DisplayedItemClass;

	UPROPERTY(Transient)
	TSubclassOf<AItemBase> ThirdPersonDisplayedItemClass;

	void SelectFirstSlot();
	void SelectSecondSlot();
	/** True when the drop key works: while playing and while downed, not once escaped, dead or held by a monster */
	bool CanDropItems() const;
	/** Number keys 3 and 4 pick the third and fourth inventory slots */
	void SelectThirdSlot();
	void SelectFourthSlot();

	/** Puts the item away and holds nothing, even with every slot full. Bound to X */
	void HolsterInput();
	void SelectNextSlot();
	void SelectPreviousSlot();
public:
	/** Local: a slot's number key (INDEX_NONE for bare hands). Ignored while knocked over */
	void SelectInventorySlot(int32 SlotIndex);

protected:

public:
	/** Running with a heavy item in both arms, as a multiple of the item's own CarryMoveSpeed. The default keeps it above the footstep MinSpeed, so monsters hear it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Heavy", meta = (ClampMin = 1))
	float CarrySprintScale = 2.6f;

	/** How long G must be held over the shotgun or shells before the wheel picks how many shells to drop */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Drop", meta = (ClampMin = 0, Units = "s"))
	float ShellDropHoldTime = 0.3f;
protected:
	void RefreshLocalHeldItem();
	void RefreshHeldMesh(UStaticMeshComponent* HeldMeshComponent, UStaticMeshComponent* PartComponent, FTransform& PartBase,
		UStaticMeshComponent* Part2Component, FTransform& Part2Base, USkeletalMeshComponent* ParentMesh, FName Socket, const FTransform& Offset, TSubclassOf<AItemBase> ItemClass,
		TSubclassOf<AItemBase>& CachedClass, bool bFirstPerson);

	/** Returns a point of the held item, given in the space of its moving part or else the item mesh, from the eyes along the look direction */
	bool GetHeldPointFromEyes(USkeletalMeshComponent* PoseMesh, const FQuat& Look, const FVector& EyeOffset, const FVector& Point, bool bOnPart, FVector& OutFromEyes) const;

	/** Opens the held barrels and moves the carried shells for the reload in progress */
	void UpdateReloadVisuals(UStaticMeshComponent* PartComponent, const FTransform& PartBase,
		const TArray<TObjectPtr<UStaticMeshComponent>>& Shells, const TArray<TObjectPtr<UStaticMeshComponent>>& EjectShells,
		USkeletalMeshComponent* ArmMesh) const;

	/** Turns the held moving parts that the item turns by itself, such as the music box's crank and drum */
	void UpdateHeldPartTurns() const;

	/** Returns the held item's moving part, or else the item mesh, from the eyes along the look direction */
	bool GetHeldPartFromEyes(USkeletalMeshComponent* PoseMesh, const FQuat& Look, const FVector& EyeOffset, FTransform& OutFromEyes) const;

	// 대상을 강제로 유지하지 않는 약한 참조입니다.
	// 대상이 파괴되면 IsValid()로 확인할 수 있습니다.
	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> FocusedInteractable;

	// 카메라 앞을 검사하고 상호작용 대상을 갱신합니다.
	void UpdateInteractionTarget();

	/** Local: changes the focused interactable and moves the pickup outline from the old item to the new one */
	void SetFocusedInteractable(AActor* NewTarget);

	/** Local: turns the pickup outline of an item on or off. Only this machine's view draws it */
	void SetItemOutline(AActor* Target, bool bOutlined) const;

	// E키 입력 시 현재 대상을 다시 검사하고 서버에 상호작용을 요청합니다.
	void InteractInput();

	/** E let go: stops pulling a face clinger off a teammate */
	void InteractReleased();

	/** Teammate within reach, roughly in view, with a face clinger on, or nullptr. Local */
	ADimhallowCharacter* FindClingedTeammate() const;

	/** True while this machine's player holds E on a teammate's face clinger */
	bool bPullingMask = false;

	/** Starts (or with nullptr stops) pulling the face clinger off a teammate */
	UFUNCTION(Server, Reliable)
	void ServerPullMask(ADimhallowCharacter* Victim);

	/** True while this machine's player holds E on a well crank */
	bool bCrankingWinch = false;

	/** Local: true while E is held to search a trash pile */
	bool bSearchingTrash = false;

	/** Local: true while E is held to perform the ritual at an altar */
	bool bChantingRitual = false;

	/** Starts (or with nullptr stops) turning a well crank */
	UFUNCTION(Server, Reliable)
	void ServerCrankWinch(class AWellWinchActor* Winch);

	/** Starts searching a trash pile, or stops when null */
	UFUNCTION(Server, Reliable)
	void ServerSearchTrash(class ATrashPileActor* Trash);

	/** Starts performing the ritual at an altar, or stops when null */
	UFUNCTION(Server, Reliable)
	void ServerChantRitual(class ARitualAltarActor* Altar);

	/** Puts the returned player's own body and view at the spot, so the server's move doesn't snap them */
	UFUNCTION(Client, Reliable)
	void ClientReturnFromDeath(FVector Location, float Yaw);

	/** Server: leaves the keepsake the church altar needs where the player died */
	void LeaveRelicOnServer();

	// Server: 이 함수의 본문은 서버에서 실행합니다.
	// Reliable: 연결이 유지되는 동안 재전송을 통해 전달을 보장합니다.
	//
	// 클라이언트는 자신이 소유한 캐릭터를 통해 서버에 요청합니다.
	UFUNCTION(Server, Reliable)
	void ServerRequestInteract(AActor* Target);

	bool ProcessInteractionRequest(AActor* Target);

	// G키는 선택된 슬롯만 버립니다. 위치와 아이템 종류는 서버가 결정합니다.
	// 샷건이나 탄약을 들고 G를 길게 누르면 휠로 버릴 탄 수를 고르고, 떼면 그만큼만 버립니다.
	void DropItemInput();
	void DropItemReleased();

	/** Local: true while G is held */
	bool bDropKeyHeld = false;

	/** Local: when G was pressed */
	double DropKeyDownTime = 0.0;

	/** Local: true once holding G has turned into choosing how many shells to drop */
	bool bChoosingShells = false;

	/** Local: shells to drop when G is released */
	int32 ShellDropCount = 1;

	/** Local: the shell count panel while choosing */
	UPROPERTY(Transient)
	TObjectPtr<class UShellDropWidget> ShellDropWidget;

	/** Local: starts choosing how many shells to drop, showing the panel */
	void BeginChoosingShells();

	/** Local: hides the shell count panel */
	void EndChoosingShells();

	/** Local: while G is held over shells, changes the count instead of the slot. Returns true if it did */
	bool AdjustShellDrop(int32 Step);

	// 좌클릭은 장착한 아이템 사용, R은 재장전입니다. 판정과 상태 변경은 아이템이 서버에서 처리합니다.
	bool CanUseItemInput() const;
	void UseItemPressed();
	void UseItemReleased();
	void ReloadItemInput();

	// 우클릭은 바닥 아이템을 잡아 끌기, 카트 밀기입니다. 손에 든 것은 넣어 두었다가 놓으면 다시 꺼냅니다. 좌클릭(주먹)과 겹치지 않습니다.
	/** Local: true when looking at a floor item that can be dragged and the arms aren't full */
	bool CanGrabFocusedItem() const;

	/** Local: the cart in focus when it can be pushed and the arms aren't full, or null */
	class AShoppingCartActor* GetPushableFocusedCart() const;
	void GrabPressed();
	void GrabReleased();

	/** Local: remembers the slot in hand before dragging or pushing, so it can be taken out again */
	void RememberSlotForGrab();

	/** Local: takes the remembered item out again once the button is let go */
	void UpdateRedrawAfterGrab();

	/** Local: slot that was in hand when the drag or push began, or INDEX_NONE */
	int32 GrabPutAwaySlot = INDEX_NONE;

	/** Local: when the right button was let go, to stop waiting for a drag the server refused */
	double GrabReleasedTime = 0.0;

	bool bDisconnectDropPending = false;
	float DisconnectDropRetrySeconds = 0.0f;

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;


public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Kicks the held item back and up once, such as when the shotgun fires. Cosmetic, on the machine that calls it */
	void PlayHeldRecoil();

	/**
	 *  World transform of a point on the held item's moving part, as this machine draws it: the owner's first person gun or the third person gun others see.
	 *  The first person gun is drawn with its own field of view and scale, so its point is moved to where it appears on screen
	 */
	FTransform GetHeldPartViewTransform(const FTransform& PartOffset) const;

	/** The held item's moving part this machine draws: the owner's first person part (bOutFirstPerson true) or the third person part others see */
	UStaticMeshComponent* GetViewedHeldPart(bool& bOutFirstPerson) const;

	/** Development only: switches the owner's view to an orbit camera around the third person body, or back. Mouse look turns the orbit.
	 *  Yaw is where the camera starts round the body, in degrees from its back: 180 looks at the face, 90 or 270 from the side */
	void ToggleDebugOrbitCamera(float Distance, float Yaw = 180.0f);

protected:

	/** If true, the owner looks at the third person body through the orbit camera */
	bool bDebugOrbit = false;

	/** Orbit camera direction, distance from the character and the point it circles */
	FRotator DebugOrbitRotation = FRotator(-10.0f, 180.0f, 0.0f);
	float DebugOrbitDistance = 220.0f;

	/** Places the orbit camera and keeps the third person body visible to the owner */
	void UpdateDebugOrbitCamera();

	/** Shows the owner's third person body and hides the first person arms, or the other way round */
	void ApplyDebugOrbitVisibility();

public:

	/** True while a monster is carrying this player off and the view watches it from the outside */
	bool IsSpectatingCaptor() const;

	/** Hands the view to the spectator camera while a monster is carrying this player off */
	virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) override;

protected:

	/** How far the spectator camera sits from the monster carrying this player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spectate", meta=(ClampMin="50", Units="cm"))
	float SpectateDistance = 320.0f;

	/** Radius of the probe that keeps the spectator camera out of walls and floors */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spectate", meta=(ClampMin="1", Units="cm"))
	float SpectateProbeRadius = 18.0f;

	/** Closest the spectator camera is pulled in when something is in the way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spectate", meta=(ClampMin="0", Units="cm"))
	float SpectateMinDistance = 70.0f;

	/** How fast the spectator camera slides back out once the way is clear again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spectate", meta=(ClampMin="0"))
	float SpectateReturnSpeed = 4.0f;

	/** True while this machine is showing the spectator camera */
	bool bSpectating = false;

	/** Controller yaw setting from before the carry, put back when the monster lets go */
	bool bYawBeforeCarry = false;

	/** How far out the spectator camera is right now, pulled in by whatever is in the way */
	float SpectateCurrentDistance = 0.0f;

	/** How fast the spectator camera's aim follows the monster. Lower drifts behind, higher snaps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spectate", meta=(ClampMin="1"))
	float SpectateFollowSpeed = 14.0f;

	/** Point the camera is aiming at right now, easing towards where the monster actually is */
	FVector SpectatePivotNow = FVector::ZeroVector;

	/** Turns the spectator camera on or off and hides or restores this player's body */
	void SetSpectatingCaptor(bool bOn);

	/** Places the spectator camera around the monster, kept clear of the geometry */
	void UpdateSpectateCamera(float DeltaSeconds);

	/** Where the spectator camera sits and which way it faces right now. False when nothing is carrying us */
	bool GetSpectateView(FVector& OutEye, FRotator& OutRotation) const;

public:

};
