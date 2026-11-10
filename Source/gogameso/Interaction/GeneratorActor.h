#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "GeneratorActor.generated.h"

class UStaticMeshComponent;
class AgogamesoCharacter;

// 서버 수리 진행도와 스킬 체크 결과를 관리하고 가동 상태를 복제합니다.
UCLASS(Blueprintable)
class GOGAMESO_API AGeneratorActor : public AActor, public IInteractable
{
	GENERATED_BODY()
public:
	AGeneratorActor();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UFUNCTION(BlueprintPure, Category="Generator") float GetRepairProgress() const { return RepairProgress; }
	UFUNCTION(BlueprintPure, Category="Generator") bool IsPowered() const { return RepairProgress >= 1.0f; }
	void StopRepair(AgogamesoCharacter* Character);
	bool CanRepair(const AgogamesoCharacter* Character) const;
	void ApplySkillResult(int32 Result);
	virtual FText GetInteractionText_Implementation() const override;

	// RPC가 아닙니다. 캐릭터의 서버 RPC가 거리/장애물 검사를 통과한 뒤 호출합니다.
	bool HandleInteractionRequest(AgogamesoCharacter* RequestingCharacter);

protected:
	friend class FGeneratorRepairTest;
	friend class FEscapeTest;
	friend class FDownedTest;
	UPROPERTY(ReplicatedUsing=OnRep_Progress, BlueprintReadOnly, Category="Generator") float RepairProgress = 0;
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="1")) float RepairSeconds = 30.0f;
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="0", ClampMax="1")) float GreatBonus = 0.05f;
	UPROPERTY(EditDefaultsOnly, Category="Generator", meta=(ClampMin="0", ClampMax="1")) float FailurePenalty = 0.08f;
	UPROPERTY(Transient) TArray<TObjectPtr<AgogamesoCharacter>> Repairers;
	UPROPERTY(VisibleAnywhere, Category="Generator") TObjectPtr<class UPointLightComponent> StatusLight;
	UFUNCTION() void OnRep_Progress();
	void SetProgress(float Value);
	/** Updates the authoritative repair effect state from the remaining repairers. */
	void RefreshRepairEffects();
	virtual void BeginPlay() override;
	/** Sustained effects replicate as state, including to late or newly relevant clients. */
	UPROPERTY(ReplicatedUsing=OnRep_Repairing) bool bRepairing = false;
	UFUNCTION() void OnRep_Repairing();
	/** Bright work light and audio active only while at least one player repairs. */
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UPointLightComponent> RepairLight;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UAudioComponent> RepairAudio;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class USoundSourceComponent> RepairNoise;
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class ULightSourceComponent> RepairLightSource;
	/** Optional replacement for the synthesized mechanical loop; use a looping sound. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> RepairSound;
	/** Peak work-light intensity and audible/AI noise radius. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="0", Units="cd")) float RepairLightIntensity = 3500.f;
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="1", Units="cm")) float RepairNoiseRadius = 1800.f;
	/** Engine running from the moment the repair finishes until the round ends. Only players hear it. */
	UPROPERTY(VisibleAnywhere, Category="Generator|Effects") TObjectPtr<class UAudioComponent> PoweredAudio;
	/** Engine catching, played once when the repair finishes and running straight into RunningSound. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> StartSound;
	/** Steady engine. Use a looping asset so it repeats without a gap and keeps its place while players are out of range. */
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects") TObjectPtr<class USoundBase> RunningSound;
	UPROPERTY(EditDefaultsOnly, Category="Generator|Effects", meta=(ClampMin="1", Units="cm")) float PoweredSoundRadius = 1500.f;
	/** Starts RunningSound the moment StartSound ends. */
	FTimerHandle RunningSoundTimer;
	/** Starts the engine sound once the generator is powered. */
	void RefreshPoweredAudio();
	void StartRunningSound();
	/** Plays RunningSound again if it was given a non-looping asset. */
	UFUNCTION() void OnPoweredAudioFinished();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Generator")
	TObjectPtr<UStaticMeshComponent> GeneratorMesh;
};
