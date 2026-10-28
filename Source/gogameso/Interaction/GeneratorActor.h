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
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Generator")
	TObjectPtr<UStaticMeshComponent> GeneratorMesh;
};
