#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "FaceClingerMonster.generated.h"

class ADimhallowCharacter;
class UPoseableMeshComponent;

/**
 *  Living mask that clings to a player's face
 *  Invisible while it crawls about. Once it spots a player it hangs around them giggling, and every few seconds
 *  may leap onto their face. The player then sees only the mask's inner face, walks slowly and can't use items,
 *  until a teammate pulls it off (it thrashes in their hands, then hops away or jumps onto them) or ClingDownTime passes and the player goes down.
 *  Then it turns invisible again, runs off and leaves everyone alone for a while
 */
UCLASS()
class DIMHALLOW_API AFaceClingerMonster : public AMonsterBase
{
	GENERATED_BODY()
	friend class FFaceClingerPullTest;
	friend class FFaceClingerExecuteTest;

	/** The mask itself, posed bone by bone: eyes, jaw and legs. Hidden while it crawls about */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPoseableMeshComponent> MaskMesh;

	/** Drops of blood squirting out from between the mask and the face during the execution */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UInstancedStaticMeshComponent> BloodDrops;

public:

	AFaceClingerMonster();

	/** Only frightens once the mask can be seen: it is invisible while it crawls about */
	virtual bool IsFrighteningToSee() const override;

	/** Server: a teammate starts pulling the mask off its victim */
	void StartPullOnServer(ADimhallowCharacter* Helper);

	/** Server: that teammate lets go of the mask */
	void StopPullOnServer(ADimhallowCharacter* Helper);

	/** Player whose face the mask is on, on every machine */
	ADimhallowCharacter* GetClingVictim() const { return ClingVictim; }

	/** On someone's face or in a teammate's hands: the encounter director leaves it alone until it is off */
	virtual bool CanRoam() const override { return ClingVictim == nullptr && Super::CanRoam(); }

	/** Teammate pulling the mask off right now, on every machine */
	ADimhallowCharacter* GetPuller() const { return Puller; }

	/** Teammate holding the mask in their hands just after pulling it off, while it struggles, on every machine */
	ADimhallowCharacter* GetHolder() const { return Holder; }

	/** How far the pull has got, 0 to 1, on every machine */
	float GetPullProgress() const;

	/** Share of the time to going down that has passed, but only on the victim's own screen looking out through the mask; 0 everywhere else */
	float GetOwnViewClingProgress() const { return bMaskOnCamera ? GetClingProgress() : 0.0f; }

	/** True while it is killing the face it is on, after the time ran out, on every machine */
	bool IsKillingVictim() const { return ClingVictim && ExecuteStartServerTime >= 0.0; }

	/**
	 *  On the victim's own screen during the execution: the colour gain for their view, red then black. FromGreenBlue is how much
	 *  green and blue the view had left going in. Returns false everywhere else
	 */
	bool GetOwnViewExecuteGain(float FromGreenBlue, FVector2D& OutRedAndGreenBlue) const;

	/** How long a teammate has to hold E to pull the mask off */
	float GetPullTime() const { return PullTime; }

	/** How long the puller's hands take to reach the mask and grip it */
	float GetPullGripTime() const { return PullGripTime; }

	/** Seconds since the current pull started, on every machine, or 0 with nobody pulling */
	float GetPullElapsed() const;

	/** How hard the puller is yanking right now, 0 to 1: rhythmic tugs that grow stronger as the pull goes on */
	float GetPullTug() const;

	/** How far the mask is lifted off the face right now by the pull, in cm */
	float GetPullLift() const;

	/** Where the puller stands while pulling, set when the pull starts */
	FVector GetPullSpot() const { return FVector(PullSpot); }

	/** World points on the mask's two side edges where the puller's hands grip, following the mask as it lifts. False while it's not on a face */
	bool GetGripPoints(FVector& OutA, FVector& OutB) const;

	/** The mask's own directions in the world: out of its front (away from the face), across to its +X side, and up. False while it's not on a face */
	bool GetMaskAxes(FVector& OutFront, FVector& OutAcross, FVector& OutUp) const;

	/** Server, for tests: jumps onto this player's face right away */
	void LatchForTest(ADimhallowCharacter* Victim) { LatchOnServer(Victim); }

	/** Server: jumps straight onto a player's face from a hiding place, such as a trash pile */
	void LatchFromHiding(ADimhallowCharacter* Victim) { LatchOnServer(Victim); }

protected:

	/** Crawling speed while it wanders about unseen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm/s"))
	float CrawlSpeed = 220.0f;

	/** Speed while it circles a player it has spotted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm/s"))
	float StalkSpeed = 320.0f;

	/** How near and how far from the player it circles while giggling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (Units = "cm"))
	FVector2D StalkDistance = FVector2D(250.0f, 450.0f);

	/** Time between tries at jumping onto the face, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (Units = "s"))
	FVector2D LeapInterval = FVector2D(3.0f, 5.0f);

	/** Chance that each try ends in a leap onto the face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, ClampMax = 1))
	float LeapChance = 0.5f;

	/** Farthest it leaps from */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm"))
	float LeapRange = 650.0f;

	/** How long the leap through the air takes, as seen on screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0.05, Units = "s"))
	float LeapTime = 0.3f;

	/** How long it stays on a face before the player goes down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 1, Units = "s"))
	float ClingDownTime = 45.0f;

	/** Shortest a face can hold out, however little health it has left when the mask lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0.5, Units = "s"))
	float MinClingDownTime = 3.0f;

	/** How long a teammate holds E to pull it off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0.1, Units = "s"))
	float PullTime = 5.0f;

	/** Farthest a teammate can be while pulling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm"))
	float PullReach = 330.0f;

	/** How far in front of the victim the puller stands while pulling, from the victim's middle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 20, Units = "cm"))
	float PullStanceDistance = 35.0f;

	/** How long the puller's hands take to reach the mask and grip it, at the start of the pull. Fixed whatever PullTime is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0.05, Units = "s"))
	float PullGripTime = 0.4f;

	/** Yanks per second while pulling. A longer PullTime simply means more yanks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0.1, Units = "Hz"))
	float PullTugRate = 1.4f;

	/** Strength of the yanks at the start of the pull, as a share of their strength at the end */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, ClampMax = 1))
	float PullTugStartStrength = 0.35f;

	/** How far the mask has peeled off the face by the end of the pull */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "cm"))
	float PullLift = 7.0f;

	/** How much further each full-strength yank lifts the mask for a moment */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "cm"))
	float PullTugLift = 5.0f;

	/** How much further the legs curl back round the head as the mask is lifted to its full PullLift, to keep their hold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float PullLegClutch = 28.0f;

	/** Where the puller's right wrist goes, in the mask mesh's space (X across, +Y out from the face, Z up): at the mask's side edge and set back behind its front,
	 *  so the back of the hand sits behind the mask's outline, the four fingers lie inside the mask and only the thumb shows. The left mirrors X */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull")
	FVector PullGripPoint = FVector(14.0f, -2.0f, 0.0f);

	/** PullGripPoint on the victim's own screen, where the mask floats just in front of their eyes instead of sitting on the head. Set so the four fingers show curled over the mask's edges, hooked inside it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull")
	FVector PullGripPointOwnView = FVector(15.0f, 6.0f, 0.0f);

	/** Once pulled off: how long it thrashes in the puller's hands before hopping off to the side or onto their face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "s"))
	float HeldStruggleTime = 1.2f;

	/** Where it is held while it struggles, from the holder's eyes: forward, and down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (Units = "cm"))
	FVector2D HeldOffset = FVector2D(35.0f, 15.0f);

	/** How hard it twists and jerks in the hands: how far it shakes, and how far it twists */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "cm"))
	float HeldShake = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float HeldTwist = 22.0f;

	/** How far its legs thrash open while it struggles in the hands or flies through the air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float HeldLegFlail = 40.0f;

	/** The hop off the hands to the side: how far to the side it lands, how high the hop arcs, and how long it is in the air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "cm"))
	float HopDistance = 170.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0, Units = "cm"))
	float HopHeight = 50.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pull", meta = (ClampMin = 0.05, Units = "s"))
	float HopTime = 0.55f;

	/** How long it stays on the face of a teammate it jumped onto from their hands before they go down. Shorter than the first time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 1, Units = "s"))
	float ClingDownTimeOnPuller = 30.0f;

	/** Chance that, pulled off, it jumps onto the teammate who pulled it instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, ClampMax = 1))
	float JumpToPullerChance = 0.3f;

	/** How long it leaves everyone alone once it comes off a face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "s"))
	float RestTime = 120.0f;

	/** Run speed while getting away after coming off a face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 650.0f;

	/** How far it runs off after coming off a face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 4000.0f;

	/** How far in front of the victim's eyes the mask sits on their own screen. Further leaves gaps at the sides to peek through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 5, Units = "cm"))
	float ViewDistance = 17.0f;

	/** How far in front of the head the mask sits as others see it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (Units = "cm"))
	float FaceOffset = 11.0f;

	/** Giggles heard around it while it stalks or clings, one picked at random each time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling")
	TArray<TObjectPtr<class USoundBase>> GiggleSounds;

	/** How far away the giggle can be heard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (ClampMin = 1, Units = "cm"))
	float GiggleRadius = 1200.0f;

	/** Time between giggles, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling", meta = (Units = "s"))
	FVector2D GiggleInterval = FVector2D(1.5f, 3.5f);

	/** How far the eyes dart from the middle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float EyeDartAngle = 38.0f;

	/** How long an eye holds each place, trembling, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (Units = "s"))
	FVector2D EyeHoldTime = FVector2D(0.35f, 1.1f);

	/** How hard the eyes tremble while holding */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 20, Units = "deg"))
	float EyeTremble = 3.0f;

	/** Chance that an eye goes back to the middle rather than darting to a side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 1))
	float EyeCentreChance = 0.2f;

	/** How wide the jaw opens when the teeth chatter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float JawChatterAngle = 16.0f;

	/** Teeth clacks per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0))
	float JawChatterRate = 8.0f;

	/** How hard the jaw trembles between bouts of chattering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 20, Units = "deg"))
	float JawTremble = 3.0f;

	/** How far the legs curl in to grip the head while clinging */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float LegGripCurl = 22.0f;

	/** How far the legs writhe */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float LegWrithe = 18.0f;

	/** Writhes per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0))
	float LegWritheRate = 2.6f;

	/** How hard a leg jerks now and then */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float LegTwitch = 30.0f;

	/** How hard the muscles under the inner face and the mask's body writhe while it clings (the mask material's Writhe) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Writhe", meta = (ClampMin = 0, ClampMax = 4))
	float MaskWrithe = 1.0f;

	/** How hard it writhes while a teammate is pulling it off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Writhe", meta = (ClampMin = 0, ClampMax = 4))
	float MaskWritheWhilePulled = 1.8f;

	/** Writhing on the victim's own screen, where the mask sits right in front of their eyes, as a share of the above */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Writhe", meta = (ClampMin = 0, ClampMax = 2))
	float MaskWritheOwnViewScale = 0.8f;

	/** How quickly the writhing grows or calms to a new strength, in strength per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Writhe", meta = (ClampMin = 0.1))
	float MaskWritheChangeRate = 2.5f;

	/** Share of the time to going down after which, on the victim's own screen only, the mask starts to grip harder, speed up, stare and close in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 0, ClampMax = 1))
	float DreadStartProgress = 0.5f;

	/** Share of the time to going down after which, on the victim's own screen, it goes into a frenzy for the last seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 0, ClampMax = 1))
	float FrenzyStartProgress = 0.8f;

	/** How much further the legs curl in round the head by the time the frenzy starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float DreadLegCurl = 20.0f;

	/** How much further the legs curl in by the end of the frenzy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float FrenzyLegCurl = 35.0f;

	/** How many times faster the legs writhe and twitch, the eyes dart, the teeth clack and it giggles by the time the frenzy starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 1))
	float DreadTempo = 1.8f;

	/** How many times faster it all goes by the end of the frenzy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 1))
	float FrenzyTempo = 3.5f;

	/** How hard the eyes tremble by the end, once all four stare straight at the victim */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 0, ClampMax = 20, Units = "deg"))
	float FrenzyEyeTremble = 6.0f;

	/** How close in front of the victim's eyes the mask has crept by the end (it starts at ViewDistance). Keep it past the near clip plane */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Dread", meta = (ClampMin = 5, Units = "cm"))
	float DreadViewDistance = 14.0f;

	/** How long the execution lasts once the time on the face runs out, before the victim goes down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0.5, Units = "s"))
	float ExecuteTime = 3.0f;

	/** On the victim's screen: how far the mask rams in towards their eyes at the start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteRamDistance = 4.0f;

	/** On the victim's screen: how long ramming in takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0.05, Units = "s"))
	float ExecuteRamTime = 0.25f;

	/** On the victim's screen: how wide the mouth gapes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float ExecuteMouthGape = 42.0f;

	/** On the victim's screen: how far the eyes surge out towards them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteEyeRush = 5.0f;

	/** On the victim's screen: how far the eyes crowd in towards the mouth, as a share of the way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0, ClampMax = 1))
	float ExecuteEyeGather = 0.45f;

	/** On the victim's screen: share of the execution by which the view has gone fully red */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0.05, ClampMax = 1))
	float ExecuteRedShare = 0.45f;

	/** On the victim's screen: share of the execution after which the red fades to black */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute", meta = (ClampMin = 0, ClampMax = 1))
	float ExecuteBlackShare = 0.7f;

	/** Whether blood squirts from under the mask during the execution. Off to keep the age rating down; the red on the victim's screen stays */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood")
	bool bBloodSpurts = false;

	/** Time between spurts of blood from under the mask, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (Units = "s"))
	FVector2D BloodSpurtInterval = FVector2D(0.14f, 0.3f);

	/** How long each spurt keeps gushing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0.02, Units = "s"))
	float BloodSpurtLength = 0.16f;

	/** Jets of blood in each spurt, each from its own place round the rim, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood")
	FIntPoint BloodJetsPerSpurt = FIntPoint(2, 4);

	/** Drops each jet throws out per second while it gushes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0))
	float BloodDropsPerSecond = 900.0f;

	/** How far the drops of a jet stray from its line: small keeps it a thick stream */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, ClampMax = 1))
	float BloodJetSpread = 0.28f;

	/** Share of the drops that break off as a fine spray round the jet instead of running in it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, ClampMax = 1))
	float BloodSprayShare = 0.35f;

	/** How far the spray strays from the jet's line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, ClampMax = 1))
	float BloodSpraySpread = 0.65f;

	/** How fast a jet shoots out, picked at random between the two for each jet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (Units = "cm/s"))
	FVector2D BloodSpeed = FVector2D(280.0f, 600.0f);

	/** Size of a drop, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (Units = "cm"))
	FVector2D BloodDropSize = FVector2D(0.15f, 0.5f);

	/** How quickly the air slows the fine drops, per second: high makes the jet burst out and hang as a mist */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0))
	float BloodDrag = 4.5f;

	/** How long a drop of the mist hangs in the air before it is gone, if it does not reach the ground first, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (Units = "s"))
	FVector2D BloodMistLife = FVector2D(0.35f, 0.9f);

	/** How far along its flight a drop is drawn, as the time it travels: long enough that the drops of a jet run together into one stream */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, Units = "s"))
	float BloodStreakTime = 0.012f;

	/** Longest a flying drop is drawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, Units = "cm"))
	float BloodStreakMaxLength = 4.0f;

	/** How far out from the middle of the mask the blood squirts from, round its rim */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood", meta = (ClampMin = 0, Units = "cm"))
	float BloodRimRadius = 10.0f;

	/** Colour of the blood */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood")
	FLinearColor BloodColor = FLinearColor(0.08f, 0.0f, 0.002f);

	/** Wet sound with each spurt, one picked at random each time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Execute|Blood")
	TArray<TObjectPtr<class USoundBase>> BloodSpurtSounds;

	/** Played once as the execution starts, one picked at random */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound")
	TArray<TObjectPtr<class USoundBase>> ExecuteSounds;

	/** Played as the mask lands on a face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound")
	TObjectPtr<class USoundBase> LatchSound;

	/** Looped for as long as the mask is on a face */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound")
	TObjectPtr<class USoundBase> ClingLoopSound;

	/** Played over the loop now and then while on a face, one picked at random each time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound")
	TArray<TObjectPtr<class USoundBase>> ClingSounds;

	/** Seconds between the cling sounds, picked at random between the two. Shorter as the victim's time runs out on their own screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound", meta = (Units = "s"))
	FVector2D ClingSoundInterval = FVector2D(0.6f, 1.8f);

	/** Heard while a teammate pulls the mask off, stopped if they let go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound")
	TObjectPtr<class USoundBase> PullSound;

	/** How loud the loop under the cling sounds is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound", meta = (ClampMin = 0))
	float ClingLoopVolume = 0.7f;

	/** Multiplier on every sound the mask makes: giggles, the latch, cling sounds and loop, the pull, the execution and blood */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Sound", meta = (ClampMin = 0, ClampMax = 2))
	float MaskSoundVolume = 0.85f;

	//~Begin AMonsterBase interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void UpdateState() override;
	virtual bool CanTouchAttack() const override { return false; }

	/** Never pounds on a closed door. Somebody behind one is given up */
	virtual bool CanBreakDoors() const override { return false; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	//~End AMonsterBase interface

	/** Player whose face it is on */
	UPROPERTY(ReplicatedUsing = OnRep_ClingVictim)
	TObjectPtr<ADimhallowCharacter> ClingVictim;

	/** Where it leapt from, so every machine shows the leap */
	UPROPERTY(Replicated)
	FVector_NetQuantize LeapFrom;

	/** Teammate pulling it off */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Puller;

	/** Server world time the pull started, on every machine */
	UPROPERTY(Replicated)
	double PullStartServerTime = 0.0;

	/** Where the puller stands for the current pull, on every machine */
	UPROPERTY(Replicated)
	FVector_NetQuantize PullSpot;

	/** Teammate holding it after pulling it off, while it struggles */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Holder;

	/** Server world time it came off into the holder's hands */
	UPROPERTY(Replicated)
	double HeldStartServerTime = 0.0;

	/** The hop off the hands: where from, where it lands, and the server world time it set off (negative when not hopping) */
	UPROPERTY(Replicated)
	FVector_NetQuantize HopFrom;
	UPROPERTY(Replicated)
	FVector_NetQuantize HopTo;
	UPROPERTY(Replicated)
	double HopStartServerTime = -1.0;

	/** Server: whether the current struggle in the hands ends with a jump onto the holder's face rather than a hop off */
	bool bHoldEndsOnHolder = false;

	/** How long the current face has before going down: ClingDownTime, or ClingDownTimeOnPuller after jumping from the hands. On every machine */
	UPROPERTY(Replicated)
	float CurrentClingDownTime = 45.0f;

	/** Server world time it went onto the current face, on every machine */
	UPROPERTY(Replicated)
	double ClingStartServerTime = 0.0;

	/** Server world time the execution of the current face started, on every machine. Negative when not executing */
	UPROPERTY(Replicated)
	double ExecuteStartServerTime = -1.0;

	/** Share of the execution that has passed, 0 to 1, or -1 when not executing */
	float GetExecuteProgress() const;

	/** One drop of blood in the air */
	struct FBloodDrop
	{
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Size = 1.0f;
		float FloorZ = 0.0f;
		float BornAt = 0.0f;
		float Life = 1.0f;
	};
	TArray<FBloodDrop> Blood;

	/** Local world time of the next spurt during the execution, and until when the current one gushes */
	float NextSpurtTime = 0.0f;
	float SpurtUntil = -1.0f;

	/** The current spurt's jets: where on the rim (angle) and how fast, and drops owed but not yet thrown */
	struct FBloodJet
	{
		float Angle = 0.0f;
		float Speed = 0.0f;
		float Owed = 0.0f;
	};
	TArray<FBloodJet> Jets;

	/** Height of the ground under the victim for the current spurt */
	float SpurtFloorZ = 0.0f;

	/** Squirts blood out from under the mask now and then during the execution, flies and lands it. Every machine but a dedicated server */
	void UpdateBlood(float DeltaTime);

	/** Share of the time to going down that has passed on the current face, 0 when on no face */
	float GetClingProgress() const;

	/** On the victim's own screen only: how far into the dread (0 to 1) and into the frenzy (0 to 1) the cling is. Both 0 everywhere else */
	void GetOwnViewDread(float& OutDread, float& OutFrenzy) const;

	/** How many times faster the mask moves right now: above 1 only on the victim's own screen as time runs out */
	float GetDreadTempo() const;

	/** Server world time, the same on every machine */
	double ServerNow() const;

	/** Where it is held in the holder's hands, without the struggle: mask front towards the holder */
	FTransform GetHeldTransform() const;

	/** True while it is in the air hopping off the hands, on every machine */
	bool IsHopping() const;

	/** Server: comes off the face into the puller's hands and starts struggling */
	void PullOffIntoHandsOnServer(ADimhallowCharacter* Helper);

	/** Server: the struggle is over, so it hops off to the side and runs, or jumps onto the holder's face */
	void EndHoldOnServer();

	/** Server: invisible again, it scuttles away from Away and leaves everyone alone for a while */
	void RunOffOnServer(const FVector& Away);

	/** Places the mask in the holder's hands, twisting and jerking, or along its hop. Every machine but a dedicated server */
	void PlaceMaskOffFace();

	/** Puts the mask on the victim's face on this machine, or takes it off */
	UFUNCTION()
	void OnRep_ClingVictim();

	/** Server: jumps onto the player's face */
	void LatchOnServer(ADimhallowCharacter* Victim);

	/** Server: comes off the face. With bRunOff it runs away and rests; without, it is about to jump onto someone else */
	void ReleaseOnServer(bool bRunOff);

	/** Lets go of the face it clings to when it dies */
	virtual void OnDied() override { if (ClingVictim) ReleaseOnServer(false); }

	/** Server: the cling and the pull, checked every frame */
	void TickClingOnServer();

	/** Lays the eyes, jaw and legs out on the mask for this frame */
	void UpdateMaskPose(float DeltaTime);

	/** Plays the giggle now and then while it stalks or clings */
	void UpdateGiggle();

	/** Puts the mask on the victim: just in front of their camera on their own screen in first person, on their head everywhere else */
	void PlaceMaskOnVictim();

	/** Whether the mask last went in front of the victim's camera rather than on their head */
	bool bMaskOnCamera = false;

	/** Soft light just behind the victim's eyes on their own screen, so the inside of the mask stays readable whichever way they look */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UPointLightComponent> MaskFillLight;

	/** How bright that light is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Cling|Pose", meta = (ClampMin = 0, Units = "cd"))
	float MaskFillIntensity = 0.35f;

	/** Server: player it is circling, if any */
	TWeakObjectPtr<ADimhallowCharacter> StalkTarget;

	/** Server: world time of the next try at leaping */
	float NextLeapRollTime = 0.0f;

	/** Server: world time of the next new spot to circle to */
	float NextStalkMoveTime = 0.0f;

	/** Server: world time until which it leaves everyone alone */
	float RestUntil = -1.0f;

	/** Server: world time it went onto the current face */
	float ClingStartTime = 0.0f;

	/** Full-health time of the current cling (ClingDownTime or ClingDownTimeOnPuller): the face loses all its health over this long */
	float ClingFullDownTime = 30.0f;

	/** Server: sets how long the victim holds out from their health: the full time at full health, less the more they have lost */
	void StartClingClock(ADimhallowCharacter* Victim, float FullDownTime);

	/** Local world time the mask landed on the current face, for the leap */
	float LatchLocalTime = -100.0f;

	/** Local world time of the next giggle */
	float NextGiggleTime = 0.0f;

	/** Local world time of the next cling sound over the loop */
	float NextClingSoundTime = 0.0f;

	/** What the sounds last saw on this machine, to catch the moment something starts */
	bool bSoundWasHeld = false;
	double SoundExecuteStart = -1.0;

	/** The cling loop and the pull, on this machine */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> ClingLoopAudio;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> PullAudio;

	/** Plays a sound from the mask (or where the body is while it's hidden) */
	void PlayMaskSound(class USoundBase* Sound, float Volume = 1.0f, float PitchVariation = 0.08f);

	/** Keeps the cling loop, the cling sounds, the pull and the execution sound going with the replicated state */
	void UpdateClingSounds();

	/** Stops the loops on this machine */
	void StopClingSounds();

	/** Rest pose of every bone in component space */
	TArray<FTransform> RestPose;

	/** This machine's copy of the mask material, whose Writhe drives the muscles and body moving */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> MaskMaterial;

	/** Writhe strength shown right now on this machine */
	float CurrentWrithe = 0.0f;

	/** Time for the legs' writhing and the jaw's clacking, run faster as the dread grows so speeding up never jumps */
	float PoseClock = 0.0f;

	/** Eases the mask material's writhing towards how hard it should writhe right now */
	void UpdateMaskWrithe(float DeltaTime);

	/** Per eye: where it is looking (yaw, pitch), where it is darting to, and when it moves next */
	struct FEyeState
	{
		FVector2D Look = FVector2D::ZeroVector;
		FVector2D Target = FVector2D::ZeroVector;
		float NextMoveTime = 0.0f;
		int32 Bone = INDEX_NONE;
	};
	TArray<FEyeState> Eyes;

	/** Per leg: its three bones, the axis it curls about, and its own timing */
	struct FLegState
	{
		int32 Bones[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
		FVector CurlAxis = FVector::XAxisVector;
		FVector SwayAxis = FVector::ZAxisVector;
		float Phase = 0.0f;
		float TwitchStart = -100.0f;
		float NextTwitchTime = 0.0f;
	};
	TArray<FLegState> Legs;

	/** Jaw bone, and whether it is chattering or trembling until when */
	int32 JawBone = INDEX_NONE;
	bool bJawChattering = false;
	float JawModeUntil = 0.0f;
};
