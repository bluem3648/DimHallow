#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HitEffectComponent.generated.h"

class UHitEffectWidget;

/**
 *  Flashes a colored vignette on the owning player's screen whenever its owner takes damage.
 *  Only the player who was hit sees it
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UHitEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Color of the vignette */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Effect")
	FLinearColor HitEffectColor = FLinearColor(1.0f, 0.0f, 0.0f);

	/** Opacity at the screen edge at the moment of the hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Effect", meta = (ClampMin = 0, ClampMax = 1))
	float HitEffectMaxOpacity = 0.7f;

	/** Time the vignette takes to fade out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Effect", meta = (ClampMin = 0, Units = "s"))
	float HitEffectDuration = 0.8f;

	/** How far the vignette reaches in from each edge, as a fraction of the screen. The middle stays clear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Effect", meta = (ClampMin = 0, ClampMax = 0.5))
	float HitEffectEdgeSize = 0.25f;

protected:

	/** Overlay that paints the vignette. Created on the owning player's machine the first time it's needed */
	UPROPERTY(Transient)
	TObjectPtr<UHitEffectWidget> HitEffectWidget;

public:

	/** Constructor */
	UHitEffectComponent();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called on the server when damage is applied to the owner */
	UFUNCTION()
	void OnOwnerTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	/** Tells the owning player's machine to show the effect */
	UFUNCTION(Client, Unreliable)
	void ClientPlayHitEffect();

public:

	/** Flashes the vignette on this machine, if the owner is its local player. Restarts it if already playing */
	UFUNCTION(BlueprintCallable, Category="Hit Effect")
	void PlayHitEffect();

	/** Returns the vignette's current opacity, zero when it isn't showing */
	UFUNCTION(BlueprintPure, Category="Hit Effect")
	float GetCurrentOpacity() const;
};
