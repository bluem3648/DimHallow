#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "CrowbarItem.generated.h"

/**
 *  Red steel wrecking bar, held in one hand. Each click swings it once; the blow lands a moment into the swing on
 *  whatever is just in front of the holder's eyes. A monster it hits takes damage and is stunned for a while: it stands
 *  still and doesn't grab anyone who touches it, and one in the middle of an execution lets its victim go.
 *  The swing and the blow are heard by the players nearby, but monsters don't hear them. Wears out after a number of
 *  blows on monsters or players (walls and empty air don't count) that grows with each upgrade; fully upgraded it never breaks
 */
UCLASS()
class DIMHALLOW_API ACrowbarItem : public AItemBase
{
	GENERATED_BODY()
	friend class FCrowbarTest;

public:

	/** Constructor */
	ACrowbarItem();

	/** Winds the arm back and brings the bar down across the body while a swing plays */
	virtual bool GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const override;

	/** Bigger swing on the body teammates see: the arm goes up over the shoulder and chops down in front */
	virtual bool GetThirdPersonUseHandMotion(FVector& OutShift, FRotator& OutTilt) const override;

	/** Plays the swing motion on the upper body teammates see, sped up so the blow lands when the hit is checked */
	virtual bool GetUseBodyAnimation(class UAnimSequenceBase*& OutAnimation, float& OutTime, float& OutAlpha) const override;

	/** Returns how far through the current swing the holder is, 0 to 1, or a negative value when not swinging */
	UFUNCTION(BlueprintPure, Category="Item|Crowbar")
	float GetSwingProgress() const;

	/** Three levels: more blows before it breaks, then never; a little more damage to monsters */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }

	/** Shows the blows left in the inventory slot, or the name when it never breaks */
	virtual FText GetSlotLabel() const override;

	/** Blows it takes at this upgrade level before breaking, or 0 when it never breaks */
	int32 GetMaxBlows() const;

	/** Blows left before it breaks, or -1 when it never breaks */
	UFUNCTION(BlueprintPure, Category="Item|Crowbar")
	int32 GetBlowsLeft() const;

	/** Blows already landed on monsters or players, kept with the item between rounds */
	int32 GetBlowsUsed() const { return BlowsUsed; }

	/** Server: sets the blows already landed, when the item comes back from the last round */
	void SetBlowsUsed(int32 Used);

protected:

	/** Damage a blow deals to a monster, by upgrade level */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0))
	TArray<float> UpgradeDamage = { 40.0f, 45.0f, 50.0f };

	/** Blows on monsters or players before it breaks, by upgrade level. 0 never breaks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0))
	TArray<int32> UpgradeBlows = { 10, 20, 0 };

	/** Blows landed on monsters or players so far */
	UPROPERTY(Replicated)
	int32 BlowsUsed = 0;

	/** Delay after the breaking blow before the bar is gone, so the blow's sound and motion finish */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0, Units = "s"))
	float BreakDelay = 0.4f;

	/** Counts one blow that landed, and breaks the bar when it was the last */
	void CountBlow();

	/** Takes the worn-out bar out of the holder's hands and removes it */
	void BreakApart();

	/** Timer for BreakApart */
	FTimerHandle BreakTimer;

	/** Damage a blow deals to another player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0))
	float PlayerDamage = 20.0f;

	/** Fear a blow knocks out of a teammate it hits, snapping them out of it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0))
	float PlayerFearRelief = 20.0f;

	/** How long a blow stuns a monster. Stunned, it stands still and doesn't grab anyone who touches it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0, Units = "s"))
	float StunDuration = 1.5f;

	/** Shortest time from one swing to the next */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0.1, Units = "s"))
	float SwingInterval = 0.8f;

	/** Time from the click to the blow landing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0, Units = "s"))
	float HitDelay = 0.2f;

	/** Length of the whole swing motion, wind-up to recovery */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0.1, Units = "s"))
	float SwingDuration = 0.55f;

	/** How far in front of the holder's eyes the blow reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0, Units = "cm"))
	float Reach = 170.0f;

	/** Thickness of the blow: how far off the aim line it still hits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar", meta = (ClampMin = 0, Units = "cm"))
	float HitRadius = 30.0f;

	/** Hand at the top of the wind-up, from where it holds the bar: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (Units = "cm"))
	FVector WindUpShift = FVector(-2.0f, 2.0f, 6.0f);

	/** Turn of the hand at the top of the wind-up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion")
	FRotator WindUpTilt = FRotator(17.0f, 0.0f, 5.0f);

	/** Hand at the end of the blow, low and across the body */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (Units = "cm"))
	FVector StrikeShift = FVector(6.0f, -16.0f, 8.0f);

	/** Turn of the hand at the end of the blow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion")
	FRotator StrikeTilt = FRotator(-10.0f, -20.0f, -35.0f);

	/** Body teammates see: hand at the top of the wind-up, over the shoulder. X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (Units = "cm"))
	FVector ThirdPersonWindUpShift = FVector(-15.0f, 10.0f, 40.0f);

	/** Body teammates see: turn of the hand at the top of the wind-up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion")
	FRotator ThirdPersonWindUpTilt = FRotator(80.0f, 0.0f, 10.0f);

	/** Body teammates see: hand at the end of the blow, low in front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (Units = "cm"))
	FVector ThirdPersonStrikeShift = FVector(30.0f, -15.0f, -15.0f);

	/** Body teammates see: turn of the hand at the end of the blow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion")
	FRotator ThirdPersonStrikeTilt = FRotator(-90.0f, 0.0f, -20.0f);

	/** Upper-body motion teammates see during a swing: raising the bar overhead and bringing it down in front. Replaces the third-person hand motion above when set */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Motion")
	TObjectPtr<class UAnimSequenceBase> SwingAnimation;

	/** Time in SwingAnimation the swing starts from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0, Units = "s"))
	float SwingAnimationStart = 0.13f;

	/** Time in SwingAnimation the bar comes down, shown when the hit is checked */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0, Units = "s"))
	float SwingAnimationImpact = 0.9f;

	/** Time in SwingAnimation shown when the swing ends */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0, Units = "s"))
	float SwingAnimationEnd = 1.5f;

	/** Share of the swing the upper body takes to blend into SwingAnimation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0.01, ClampMax = 0.5))
	float SwingAnimationBlendIn = 0.08f;

	/** Share of the swing at its end the upper body takes to blend back to holding */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0.01, ClampMax = 0.9))
	float SwingAnimationBlendOut = 0.35f;

	/** Share of the swing spent winding up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0.05, ClampMax = 0.9))
	float WindUpShare = 0.25f;

	/** Share of the swing at which the bar has come all the way down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Crowbar|Motion", meta = (ClampMin = 0.1, ClampMax = 0.95))
	float StrikeShare = 0.45f;

	/** Hand move and turn at this point of the swing, between rest, the given wind-up and the given end of the blow */
	bool GetSwingMotion(const FVector& UpShift, const FRotator& UpTilt, const FVector& DownShift, const FRotator& DownTilt, FVector& OutShift, FRotator& OutTilt) const;

	/** Air rushing past the bar, played on every swing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TObjectPtr<class USoundBase> SwingSound;

	/** Blow landing on a monster or a person */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TObjectPtr<class USoundBase> HitSound;

	/** Bar striking a wall, the ground or anything else that isn't metal: dirt, stone, wood and surfaces with no type */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TObjectPtr<class USoundBase> HitHardSound;

	/** Bar striking metal (Physical Surface named Metal) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TObjectPtr<class USoundBase> HitMetalSound;

	/** Without a Metal Physical Surface, a struck material or mesh whose name holds one of these words counts as metal */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TArray<FString> MetalKeywords = { TEXT("Metal"), TEXT("Iron"), TEXT("Steel"), TEXT("Rust"), TEXT("Galv"), TEXT("Junk"), TEXT("Tin"), TEXT("Generator"), TEXT("Battery") };

	/** Bar striking a dead monster's body */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Sound")
	TObjectPtr<class USoundBase> HitCorpseSound;

	/** Dust kicked off a hard surface the bar strikes */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Crowbar|Effects")
	TObjectPtr<class UNiagaraSystem> HitHardEffect;

	/** Server world time the current swing started at, or negative before the first one */
	UPROPERTY(Replicated)
	double SwingStartTime = -1.0;

	/** Server: world time of the last swing, for the interval */
	double LastSwingTime = -1.0e9;

	/** Lands the blow partway into the swing */
	FTimerHandle HitTimer;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Swings the bar, unless the last swing is too recent */
	virtual void StartUse() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: hits whatever is in front of the holder now. Returns the actor that took the blow, if any */
	AActor* LandBlow();

	/** Shows where the bar struck a hard surface on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitHard(FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal, uint8 Surface);

	/** What the bar struck, for its sound: 0 anything hard, 1 metal, 2 a dead body */
	uint8 ClassifySurface(const FHitResult& Hit) const;

	/** Returns the server's world time on this machine */
	double GetServerTime() const;
};
