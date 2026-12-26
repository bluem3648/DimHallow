#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHealthChangedDelegate, float, NewHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHealthDepletedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHealthRestoredDelegate);

/**
 *  Whether the owner is still standing. Listens to damage applied to its owner.
 *  Players lose health by the damage they take (a monster's attack, a teammate's shotgun) and go down at zero.
 *  A monster's hit takes its AttackDamage; for a monster with an execution, the hit that would bring the player to zero
 *  is the execution instead (AMonsterBase::AttackDamage)
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()
	friend class FDownedTest;
	friend class FMedkitTest;
	friend class FPurchaseCarryOverTest;
	friend class FChurchAltarTest;

public:

	/** Health the owner starts with */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health", meta = (ClampMin = 0))
	float MaxHealth = 100.0f;

	/** Any hit, however small, empties health at once. Off wears health down by the damage amount instead; a monster's hit is always fatal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	bool bAnyHitIsFatal = false;

protected:

	/** Current health. The owner is dead when it reaches zero */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing="OnRep_CurrentHealth", Category="Health")
	float CurrentHealth = 100.0f;

public:

	/** Delegate called when health changes */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FHealthChangedDelegate OnHealthChanged;

	/** Delegate called when health reaches zero */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FHealthDepletedDelegate OnDeath;

	/** Delegate called when depleted health is restored by Revive */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FHealthRestoredDelegate OnRevived;

public:

	/** Constructor */
	UHealthComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Called when damage is applied to the owner */
	UFUNCTION()
	void OnOwnerTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	/** Called on clients when health is replicated */
	UFUNCTION()
	void OnRep_CurrentHealth(float OldHealth);

public:

	/** Returns the current health */
	UFUNCTION(BlueprintPure, Category="Health")
	float GetCurrentHealth() const { return CurrentHealth; }

	/** Returns true if health has been depleted */
	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDead() const { return CurrentHealth <= 0.0f; }

	/** Server: restores depleted health to a fraction of MaxHealth. Returns false if the owner wasn't dead */
	bool Revive(float HealthFraction);

	/** Returns the health the owner starts with */
	float GetMaxHealth() const { return MaxHealth; }

	/** Server: gives back up to Amount health. Returns false if the owner is down or already at full health */
	bool Heal(float Amount);

	/** Server: takes Amount health away bit by bit without ever going below Floor, so it never knocks the owner down by itself. Returns how much was taken */
	float Drain(float Amount, float Floor);
};
