#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "ItemBase.generated.h"

class APawn;
class UAnimSequence;
class UStaticMeshComponent;
class UTexture2D;
class UElectricArcComponent;

/** What stray current is doing to a metal item */
UENUM(BlueprintType)
enum class EItemShock : uint8
{
	None,
	/** Crackles. Dropping the item now saves it */
	Warning,
	/** Doesn't work until the time is up */
	Shorted
};

/**
 *  An item that lies in the world and can be carried in a player's inventory.
 *  Picking it up keeps the same actor alive: it's hidden, attached to the holder's camera and keeps its own state
 *  (ammo, on/off), so the state follows the item when it's dropped and picked up by someone else.
 *  All state changes run on the server. Use requests are sent through this actor, which the holder owns
 */
UCLASS()
class DIMHALLOW_API AItemBase : public AActor, public IInteractable
{
	GENERATED_BODY()
	friend class FItemUseTest;
	friend class FMedkitTest;
	friend class FItemPhysicsTest;

protected:

	/** Shape of the item on the floor. Also used to draw it in the holder's hands */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	/** Prompt shown when looking at the item on the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText InteractionText;

	/** Name shown in the inventory slot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText DisplayName;

	/** Picture of the item shown in the inventory slot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<UTexture2D> Icon;

	/**
	 *  How long an item lies untouched on the floor before the server stops checking it for changes every network update (net dormancy).
	 *  Any change still reaches every machine: picking it up wakes it, and ForceNetUpdate sends a change made while it rests
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Network", meta = (ClampMin = 0, Units = "s"))
	float FloorRestDelay = 2.0f;

	/** Held with both hands, like the shotgun: the left hand supports the front of the item. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item")
	bool bHeldWithBothHands = false;

	/**
	 *  Carried in both arms like the generator battery: picking it up puts it straight into the arms (not a pocket), and while it is held
	 *  the holder cannot switch to or use another item or pick anything up until they put it down (G). It falls when they go down
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy")
	bool bHeavyCarry = false;

	/** Fastest the holder can move while carrying it in both arms. 0 sets no limit */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (ClampMin = 0, Units = "cm/s", EditCondition = "bHeavyCarry"))
	float CarryMoveSpeed = 0.0f;

	/** Carried over the left shoulder instead of in front, such as the drum or the bound carcass. The holder's upper body plays the shoulder carry motion */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (EditCondition = "bHeavyCarry"))
	bool bShoulderCarry = false;

	/** Where the item sits from the seat between the holder's left shoulder and neck, along the way the holder faces: X forward, Y right, Z up */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (Units = "cm", EditCondition = "bShoulderCarry"))
	FVector ShoulderCarryOffset = FVector::ZeroVector;

	/** Turn of the item on the shoulder from the way the holder faces */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (EditCondition = "bShoulderCarry"))
	FRotator ShoulderCarryRotation = FRotator::ZeroRotator;

	/** Only on the holder's own screen: where the item sits from the eyes, along the view: X forward, Y right, Z up. On the real shoulder it would be out of sight */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (Units = "cm", EditCondition = "bShoulderCarry"))
	FVector ShoulderCarryViewOffset = FVector(30.0f, -40.0f, -5.0f);

	/** Only on the holder's own screen: turn of the item from the view */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Heavy", meta = (EditCondition = "bShoulderCarry"))
	FRotator ShoulderCarryViewRotation = FRotator::ZeroRotator;

	/** Point on the item, from its pivot, that sits in the holder's palm. Item axes: X points away from the holder, Z up */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector HandGripPoint = FVector::ZeroVector;

	/** Extra turn of the item in the holder's hand, such as tipping a coin up to face the holder */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	FRotator HandGripRotation = FRotator::ZeroRotator;

	/** How far the holder's fingers close around the item. Thin items take more, wide ones less. Negative straightens them past their rest pose */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (ClampMin = -30, ClampMax = 90, Units = "deg"))
	float HandFingerCurl = 35.0f;

	/** Extra move of the item in the hand on the full body (third person) only, in item space. The full body's hand is shaped differently from the first-person arms */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector ThirdPersonGripShift = FVector::ZeroVector;

	/** Bend of each finger on its own instead of HandFingerCurl, in the order index, middle, ring, pinky: X the knuckle, Y the middle joint, Z the tip joint. Needs all four entries */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	TArray<FVector> HandFingerJointCurls;

	/** How far the holder's thumb bends over the item. Negative bends it back */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float HandThumbCurl = 15.0f;

	/** How far the holder's four fingers fan apart from the middle finger. Negative closes them together. The thumb is left alone */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (ClampMin = -30, ClampMax = 30, Units = "deg"))
	float HandFingerSpread = 0.0f;

	/** Turn of the thumb's root joint, so the thumb can lie across the item instead of along it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	FRotator HandThumbRotation = FRotator::ZeroRotator;

	/** Turn of the holder's whole hand around the palm, along the look direction, such as pointing the fingers up to wrap a forward-pointing flashlight */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	FRotator HandTurn = FRotator::ZeroRotator;

	/**
	 *  If true, the item stays put in the holder's view at HeldViewTransform and the right hand reaches for it.
	 *  HandGripPoint and HandGripRotation then place the hand bone on the item, in item space
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	bool bFixedInView = false;

	/** Where the item sits from the holder's eyes along the look direction while bFixedInView is set: X forward, Y right, Z up */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (EditCondition = "bFixedInView"))
	FTransform HeldViewTransform;

	/** Lowest look pitch the item follows while fixed in view. Looking further down leaves it where it was, so a big item held low
	 *  does not swing back into the chest. -90 follows the view all the way */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (ClampMin = -90, ClampMax = 0, Units = "deg", EditCondition = "bFixedInView"))
	float HeldViewMinPitch = -90.0f;

	/** Animation whose hands hold this item, such as a gun stance. Only the hands' grip on the item is used: their angles, fingers and spacing along the line from the right hand to the left. None places the hands in code */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	TObjectPtr<UAnimSequence> HoldPoseAnimation;

	/** Time in the hold animation to take the pose from */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (ClampMin = 0, Units = "s"))
	float HoldPoseTime = 0.0f;

	/** Aim of the item and the hands holding it, relative to the look direction. Zero points the line from the right hand to the left hand where the holder looks */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	FRotator HoldPoseTurn = FRotator::ZeroRotator;

	/** Moves the right hand from the holder's two-handed hand position along the look direction: X forward, Y right, Z up. The left hand follows */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector HoldPoseOffset = FVector::ZeroVector;

	/** Where the holder's other hand holds a two-handed item, such as under the shotgun's forend. On the moving part if there is one, else on the item. Zero lets the holder place the hand */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector SupportHandPoint = FVector::ZeroVector;

	/** If true, the other hand also turns to SupportHandRotation on the item, such as gripping a handle from the side, instead of cupping it from below */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	bool bTurnSupportHand = false;

	/** Turn of the other hand's bone on the item, in item space, while bTurnSupportHand is set */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (EditCondition = "bTurnSupportHand"))
	FRotator SupportHandRotation = FRotator::ZeroRotator;

	/** Moves the holder's hand for this item along the look direction: X forward, Y right, Z up. Used to keep the arm low when the hand turns */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector HandShift = FVector::ZeroVector;

	/** First-person view only: turns the hand and the item in it together, along the look direction, such as standing a long bar up from below the screen. Teammates see the hand as usual */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold")
	FRotator FirstPersonHandTurn = FRotator::ZeroRotator;

	/** First-person view only: moves the hand and the item in it along the look direction: X forward, Y right, Z up. Teammates see the hand as usual */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Hold", meta = (Units = "cm"))
	FVector FirstPersonHandShift = FVector::ZeroVector;

	/** Offset from the holder's camera while carried. Lights and muzzles on the item point along its forward axis */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FTransform HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));

	/** Played for everyone nearby when the item is picked up */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound")
	TObjectPtr<class USoundBase> PickupSound;

	/** How far the item's own sounds, such as switching on or reloading, carry */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound", meta = (ClampMin = 0, Units = "cm"))
	float ItemSoundRadius = 1500.0f;

	/** Weight of the item lying in the world. 0 works it out from the item's size. Heavier items are kicked less far and drag slower */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, Units = "kg"))
	float ItemMassKg = 0.0f;

	/** Heaviest weight a kick still sends at full speed. Heavier items take a smaller share of the kick */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0.01, Units = "kg"))
	float KickFullSpeedMassKg = 0.5f;

	/** How quickly the item slows down while sliding or flying */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0))
	float FloorSlideDamping = 0.4f;

	/** If true, the item falls, tumbles and can be kicked while it lies in the world. Needs simple collision on the mesh */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics")
	bool bSimulateOnFloor = true;

	/** How much the item bounces when it lands. 0 doesn't bounce at all */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, ClampMax = 1))
	float FloorBounciness = 0.1f;

	/** How hard the item grips the ground it slides on */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, ClampMax = 2))
	float FloorFriction = 0.8f;

	/** Played when the item lands or knocks into something. None picks a light or a heavy sound by its weight */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound")
	TObjectPtr<class USoundBase> LandingSound;

	/** Landing sounds for items without their own: lighter than LandingHeavyMassKg, and from there on */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound")
	TObjectPtr<class USoundBase> LandingLightSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound")
	TObjectPtr<class USoundBase> LandingHeavySound;

	/** Weight from which an item lands with the heavy sound */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound", meta = (ClampMin = 0, Units = "kg"))
	float LandingHeavyMassKg = 3.0f;

	/** Hits softer than this make no sound, so sliding and settling stay quiet */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound", meta = (ClampMin = 1, Units = "cm/s"))
	float LandingMinSpeed = 120.0f;

	/** Hits this hard or harder play at full volume */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sound", meta = (ClampMin = 1, Units = "cm/s"))
	float LandingFullSpeed = 450.0f;

	/** How quickly a rolling or spinning item slows down */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0))
	float FloorRollDamping = 2.0f;

	/** Share of a walker's speed the item takes when it's kicked */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, ClampMax = 2))
	float KickSpeedScale = 0.45f;

	/** Upward speed a kick adds, so the item hops instead of scraping along */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, Units = "cm/s"))
	float KickLift = 45.0f;

	/** Slowest a walker can move and still kick the item. Slower walkers step over it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Physics", meta = (ClampMin = 0, Units = "cm/s"))
	float KickMinWalkSpeed = 80.0f;

	/** If true, the item is metal and the fallen pylon's stray current can short it out for a while */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Shock")
	bool bMetal = false;

	/** Width of the electric arcs crawling over the item */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Shock", meta = (ClampMin = 0, Units = "cm"))
	float ShockArcWidth = 0.35f;

	/** Crackle while the item is about to short out. Stopped as soon as that is over */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Shock")
	TObjectPtr<class USoundBase> ShockCrackleSound;

	/** Pop of the item shorting out */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Shock")
	TObjectPtr<class USoundBase> ShockPopSound;

	/** Dead click of trying to use a shorted item */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Shock")
	TObjectPtr<class USoundBase> ShortedUseSound;

	/** What stray current is doing to the item */
	UPROPERTY(ReplicatedUsing = OnRep_Shock)
	EItemShock Shock = EItemShock::None;

	/** Pawn carrying this item. Null while it lies in the world */
	UPROPERTY(ReplicatedUsing = OnRep_HeldState)
	TObjectPtr<APawn> Holder;

	/** If true, the holder has this item in the selected slot */
	UPROPERTY(ReplicatedUsing = OnRep_HeldState)
	bool bEquipped = false;

public:

	/** Constructor */
	AItemBase();

	/** Keeps every part of the item, such as the shotgun's barrel, from taking the ground decals' pattern */
	virtual void BeginPlay() override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Clients: stops the item's own physics first, so it really follows the cart it was fixed to */
	virtual void OnRep_AttachmentReplication() override;

	/** Returns the pickup prompt */
	virtual FText GetInteractionText_Implementation() const override;

	/** Returns the label shown in the inventory slot, such as the name and ammo count */
	virtual FText GetSlotLabel() const;

	/** Returns the item's name, such as on a shop sign */
	FText GetDisplayName() const { return DisplayName; }

	/** Returns the picture shown in the inventory slot, or null */
	UTexture2D* GetIcon() const { return Icon; }

	/** Returns the floor mesh */
	const UStaticMeshComponent* GetItemMesh() const { return ItemMesh; }

	/** Returns a part that moves on its own, such as the shotgun's barrels, drawn next to the floor mesh in the holder's hands. Null if there is none */
	virtual const UStaticMeshComponent* GetMovingPart() const { return nullptr; }

	/** Highest upgrade level this kind of item can reach at the upgrade station. 1 means it can't be upgraded */
	virtual int32 GetMaxUpgradeLevel() const { return 1; }

	/** Returns the upgrade level, 1 when never upgraded */
	UFUNCTION(BlueprintPure, Category="Item|Upgrade")
	int32 GetUpgradeLevel() const { return UpgradeLevel; }

	/** Returns true if this item can go up one more level */
	bool CanUpgrade() const { return UpgradeLevel < GetMaxUpgradeLevel(); }

	/** Server: sets the upgrade level, clamped to what the item allows. Used by the station and when restoring saved items */
	void SetUpgradeLevel(int32 NewLevel);

	/** Returns how many of this item the one actor stands for, like a slot of shells. 1 for most items */
	UFUNCTION(BlueprintPure, Category="Item|Stack")
	int32 GetStackCount() const { return StackCount; }

	/** Returns how many of this item one inventory slot may hold. 1 means it never stacks */
	int32 GetMaxStack() const { return MaxStack; }

	/** Server: sets how many items the actor stands for, from 1 to MaxStack */
	void SetStackCount(int32 Count);

	/** Server: uses up one of the stack. Returns true if some are left and the item stays in the slot */
	bool ConsumeOneFromStack();

	/** Fastest the holder may move while using this item, such as while wrapping a bandage. Negative when it doesn't slow them. Must only depend on replicated state */
	virtual float GetUseMoveSpeed() const { return -1.0f; }

	/** Returns a second part that moves on its own, such as the music box's drum next to its crank. Null if there is none */
	virtual const UStaticMeshComponent* GetSecondMovingPart() const { return nullptr; }

	/** Turn of the first (0) or second (1) moving part from its rest placement, for parts the item turns by itself such as the music box's crank */
	virtual FQuat GetMovingPartTurn(int32 PartIndex) const { return FQuat::Identity; }
	/** Whether the holder supports this item with the left hand too. */
	bool IsHeldWithBothHands() const { return bHeldWithBothHands; }

	/** Whether it is carried in both arms, blocking every other item while held (see bHeavyCarry) */
	bool IsHeavyCarry() const { return bHeavyCarry; }

	/** Whether a holder lying knocked out can still use it, such as a medkit on themselves */
	virtual bool CanUseWhileDowned() const { return false; }

	/** Fastest the holder can move while carrying it. 0 when it sets no limit */
	float GetCarryMoveSpeed() const { return bHeavyCarry ? CarryMoveSpeed : 0.0f; }

	/** Whether it is carried over the left shoulder (see bShoulderCarry) */
	bool IsShoulderCarry() const { return bHeavyCarry && bShoulderCarry; }

	/** Where it sits on the holder's shoulder, from the seat along the way the holder faces */
	FTransform GetShoulderCarryTransform() const { return FTransform(ShoulderCarryRotation, ShoulderCarryOffset); }

	/** Where it sits on the holder's own screen, from the eyes along the view */
	FTransform GetShoulderCarryViewTransform() const { return FTransform(ShoulderCarryViewRotation, ShoulderCarryViewOffset); }

	/** Returns the point on the item that sits in the holder's palm */
	FVector GetHandGripPoint() const { return HandGripPoint; }

	/** Returns the extra turn of the item in the holder's hand */
	FRotator GetHandGripRotation() const { return HandGripRotation; }

	/** Returns how far the holder's fingers close around the item */
	float GetHandFingerCurl() const { return HandFingerCurl; }
	const FVector& GetThirdPersonGripShift() const { return ThirdPersonGripShift; }
	const TArray<FVector>& GetHandFingerJointCurls() const { return HandFingerJointCurls; }

	/** Returns how far the holder's thumb bends over the item */
	float GetHandThumbCurl() const { return HandThumbCurl; }

	/** How far the holder's four fingers fan apart */
	float GetHandFingerSpread() const { return HandFingerSpread; }

	/** Returns the turn of the thumb's root joint */
	FRotator GetHandThumbRotation() const { return HandThumbRotation; }

	/** Returns the turn of the holder's hand around the palm */
	FRotator GetHandTurn() const { return HandTurn; }

	/** Returns true if the item stays put in the holder's view and the hand reaches for it */
	bool IsFixedInView() const { return bFixedInView; }

	/** Returns where the item sits in the holder's view while fixed there */
	const FTransform& GetHeldViewTransform() const { return HeldViewTransform; }

	/** Returns where the item sits in the holder's view at this look pitch: below HeldViewMinPitch it is turned back up so it stays put */
	FTransform GetHeldViewTransformAt(float ViewPitch) const
	{
		return ViewPitch < HeldViewMinPitch ? HeldViewTransform * FTransform(FRotator(HeldViewMinPitch - ViewPitch, 0.0f, 0.0f).Quaternion()) : HeldViewTransform;
	}

	/** Returns where the hand bone sits on the item while it's fixed in the holder's view, in item space */
	FTransform GetHandInItem() const { return FTransform(HandGripRotation, HandGripPoint); }

	/** Returns the animation whose arms hold this item, or null */
	UAnimSequence* GetHoldPoseAnimation() const { return HoldPoseAnimation; }

	/** Returns the time in the hold animation to take the pose from */
	float GetHoldPoseTime() const { return HoldPoseTime; }

	/** Returns the aim of the item and the hands holding it, relative to the look direction */
	FRotator GetHoldPoseTurn() const { return HoldPoseTurn; }

	/** Returns how far the right hand moves from the holder's two-handed hand position */
	FVector GetHoldPoseOffset() const { return HoldPoseOffset; }

	/** Returns where the holder's other hand holds a two-handed item, or zero to let the holder place it */
	FVector GetSupportHandPoint() const { return SupportHandPoint; }
	bool TurnsSupportHand() const { return bTurnSupportHand; }
	FRotator GetSupportHandRotation() const { return SupportHandRotation; }

	/** Returns how far the holder's hand moves for this item */
	FVector GetHandShift() const { return HandShift; }

	/** Returns the first-person-only turn and move of the hand and the item in it */
	FRotator GetFirstPersonHandTurn() const { return FirstPersonHandTurn; }
	FVector GetFirstPersonHandShift() const { return FirstPersonHandShift; }

	/** Hand motion while this item is being used, on every machine: Shift moves the hand and Tilt turns it, along the look direction. False while the hand stays put */
	virtual bool GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const { return false; }

	/** Same as GetUseHandMotion, for the body teammates see. Items whose motion looks too small on the body give a bigger one here */
	virtual bool GetThirdPersonUseHandMotion(FVector& OutShift, FRotator& OutTilt) const { return GetUseHandMotion(OutShift, OutTilt); }

	/** Motion laid over the upper body teammates see while this item is used: which animation, the time in it to show, and how much of the upper body follows it. False when there is none */
	virtual bool GetUseBodyAnimation(class UAnimSequenceBase*& OutAnimation, float& OutTime, float& OutAlpha) const { return false; }

	/** Returns the pawn carrying this item, or null */
	APawn* GetHolder() const { return Holder; }

	/** Returns true if the holder has this item in hand */
	bool IsEquipped() const { return bEquipped; }

	/** Server: hands the item to a pawn. The item stays alive and hidden */
	virtual void OnPickedUp(APawn* NewHolder);

	/** Server: puts the item back into the world at the given location, turned to the given rotation. It then falls into place */
	virtual void OnDropped(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);

	/** Server: stops the item's physics while something else carries it, such as the start lift, and lets it fall again when released */
	void SetFloorPhysicsFrozen(bool bFrozen);

	/** Server: fixes the item to a pushed cart's basket so no turn throws it out, or lets it settle on its own again (null) */
	void SetRidingOn(USceneComponent* Basket);

	/** Returns true while the item is fixed to a pushed cart */
	bool IsRiding() const { return bRiding; }

	/** Weight of the item, from ItemMassKg or worked out from its size */
	float GetItemMassKg() const;

	/** Returns true if the item lies in the world moving by physics, so a bare hand can grab and drag it */
	bool CanBeGrabbed() const;

	/** Server: marks who drags the item by hand, or null when let go. Walkers don't kick a dragged item */
	virtual void SetGrabbedBy(APawn* Grabber) { GrabbedBy = Grabber; }

	/** Returns the pawn dragging this item by hand, or null */
	APawn* GetGrabbedBy() const { return GrabbedBy.Get(); }

	/** Returns the floor mesh that physics moves */
	UStaticMeshComponent* GetFloorBody() const { return ItemMesh; }

	/** Server: puts the item in or out of the holder's hands */
	void SetEquipped(bool bNewEquipped);

	/** Server: ends a held use without unequipping, such as when the holder is downed */
	void CancelUseOnServer();

	/** Server: crackles for WarningTime and then stops working for ShortedTime. Dropping the item during the crackle saves it */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Item|Shock")
	void ShockOnServer(float WarningTime, float ShortedTime);

	/** Returns true if the item is metal and nothing is wrong with it yet */
	bool CanBeShocked() const { return bMetal && Shock == EItemShock::None; }

	/** Returns true while the item doesn't work */
	UFUNCTION(BlueprintPure, Category="Item|Shock")
	bool IsShorted() const { return Shock == EItemShock::Shorted; }

	/** Returns true while the item crackles before it shorts out */
	UFUNCTION(BlueprintPure, Category="Item|Shock")
	bool IsAboutToShort() const { return Shock == EItemShock::Warning; }

	/** Local: asks the server to start using the item (mouse button pressed) */
	void RequestStartUse();

	/** Local: asks the server to stop using the item (mouse button released) */
	void RequestStopUse();

	/** Local: asks the server to reload the item */
	void RequestReload();

protected:

	/** Server RPC for starting to use the item */
	UFUNCTION(Server, Reliable)
	void ServerStartUse();

	/** Server RPC for stopping using the item */
	UFUNCTION(Server, Reliable)
	void ServerStopUse();

	/** Server RPC for reloading the item */
	UFUNCTION(Server, Reliable)
	void ServerReload();

	/** Server: plays a one-shot sound for this item on every machine, at the holder's head or where the item lies */
	void PlayItemSound(class USoundBase* Sound);

	/** Server: keeps landing silent for a while, for items that play their own sound when put down */
	void MuteLanding(float Seconds);

	/** Server: the lying item hit something. Plays the landing sound on every machine when it was hard enough */
	UFUNCTION()
	void OnFloorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Every machine: plays the landing sound where the item is */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayLanding(float Volume);

	/** Server time from which the next landing may be heard */
	double NextLandingTime = 0.0;

	/** Plays the item sound on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayItemSound(class USoundBase* Sound);

	/** Server: item specific use. Only called while equipped by a player who can act */
	virtual void StartUse() {}

	/** Server: item specific release. Also called when the item leaves the holder's hands */
	virtual void StopUse() {}

	/** Server: item specific reload */
	virtual void Reload() {}

	/** Called on every machine when stray current starts or stops affecting the item. Subclasses switch off what no longer works */
	virtual void OnShockChanged() {}

	/** Adds the shorted state to a slot label */
	FText WithShockLabel(const FText& Label) const;

	/** How many of this item one inventory slot may hold, so a slot keeps several like shotgun shells. 1 means it never stacks */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Stack", meta = (ClampMin = 1))
	int32 MaxStack = 1;

	/** How many items this actor stands for. Synced so the slot label shows the count */
	UPROPERTY(ReplicatedUsing = OnRep_StackCount)
	int32 StackCount = 1;

	/** Redraws the holder's slot label when the count changes */
	UFUNCTION()
	void OnRep_StackCount();

	/** Adds the count to a label when the actor stands for more than one, such as "진정제 (3)" */
	FText WithStackLabel(const FText& Label) const;

	/** Upgrade level, 1 when never upgraded. Kept by this one item only */
	UPROPERTY(ReplicatedUsing = OnRep_UpgradeLevel)
	int32 UpgradeLevel = 1;

	/** Applies the upgrade on every machine */
	UFUNCTION()
	void OnRep_UpgradeLevel();

	/** Called on every machine when the upgrade level changes and at BeginPlay. Subclasses scale their numbers here */
	virtual void OnUpgradeChanged() {}

	/** Returns the entry of PerLevel for the current level (index 0 is level 1), the last entry past its end, or 1 when empty */
	float ForUpgrade(const TArray<float>& PerLevel) const;

	/** Returns the display name with the upgrade level, such as "손전등 +1", for items that have been upgraded */
	FText GetLeveledName() const;

	/** Called on every machine when the holder or equipped state changes */
	UFUNCTION()
	void OnRep_HeldState();

	/** Applies visibility, collision and attachment for the current holder. Subclasses update their lights or sounds */
	virtual void ApplyHeldState();

	/** Returns true if the holder is a local player who may use the item right now */
	bool CanHolderRequest() const;

	/** Returns true on the server if the holder may use the item right now */
	bool CanHolderUse() const;

	/** Returns true while the item does something on the floor that changes its replicated state over time, like a burning flare. It doesn't rest then */
	virtual bool IsBusyOnFloor() const { return false; }

	/** Server: lets the item rest after FloorRestDelay if it is still on the floor */
	void ScheduleFloorRest();

private:

	/** Server: lets the item lying in the world fall and tumble. Asleep, it stays put until something knocks it */
	void StartFloorPhysics(bool bAwake);

	/** Server: a walker running into the item kicks it along */
	UFUNCTION()
	void OnFloorOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Pawn dragging this item by hand */
	TWeakObjectPtr<APawn> GrabbedBy;

	/** Surface made from FloorBounciness and FloorFriction, shared by every time the item lies down */
	UPROPERTY(Transient)
	TObjectPtr<class UPhysicalMaterial> FloorSurface;

	/** Server: the body woke up (kicked, knocked, grabbed), so the item must send its movement again until it lies still */
	UFUNCTION()
	void OnFloorWake(UPrimitiveComponent* WakingComponent, FName BoneName);


	/** Server: stops checking the item for changes while it lies on the floor, or tries again later while it is busy */
	void RestOnFloor();
	/** True while the item is fixed to a pushed cart, on every machine */
	bool bRiding = false;

	/** Server: timer for resting on the floor */
	FTimerHandle FloorRestTimer;

	/** Server: changes what stray current is doing */
	void SetShock(EItemShock NewShock);

	/** Draws and sounds the change on this machine */
	UFUNCTION()
	void OnRep_Shock();

	/** Now and then a short crackle while the item is shorted */
	void CrackleWhileShorted();

	/** Lets arcs crawl over the item as it is drawn on this machine, or at the holder's hip if it's stowed in another slot. 0 goes on until stopped */
	UElectricArcComponent* DrawArcs(float Duration);

	/** Crackle drawn and heard while the item is about to short out */
	UPROPERTY(Transient)
	TObjectPtr<UElectricArcComponent> CrackleEffect;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> CrackleAudio;

	/** Server: ends the warning, then the shorted time */
	FTimerHandle ShockTimer;

	/** Next short crackle while shorted */
	FTimerHandle ShortedCrackleTimer;
};
