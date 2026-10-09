#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ExitGateActor.generated.h"

// 맵에 배치된 모든 발전기가 켜지면 탈출할 수 있는 출구입니다.
UCLASS(Blueprintable)
class GOGAMESO_API AExitGateActor : public AActor, public IInteractable
{
    GENERATED_BODY()
public:
    AExitGateActor();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual FText GetInteractionText_Implementation() const override;
    bool TryEscape(class AgogamesoCharacter* Character);
    void RefreshObjectives();
    UFUNCTION(BlueprintPure, Category="Escape") bool IsUnlocked() const { return bUnlocked; }
    UFUNCTION(BlueprintPure, Category="Escape") bool IsEveryoneEscaped() const { return TotalPlayers > 0 && EscapedPlayers == TotalPlayers; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetPoweredCount() const { return PoweredCount; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetRequiredCount() const { return RequiredCount; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetEscapedPlayers() const { return EscapedPlayers; }
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetTotalPlayers() const { return TotalPlayers; }
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape") TObjectPtr<class UStaticMeshComponent> ExitMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Escape") TObjectPtr<class UTextRenderComponent> Sign;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) bool bUnlocked = false;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) int32 PoweredCount = 0;
    UPROPERTY(ReplicatedUsing=OnRep_Objectives) int32 RequiredCount = 0;
    UPROPERTY(Replicated) int32 EscapedPlayers = 0;
    UPROPERTY(Replicated) int32 TotalPlayers = 0;
    UFUNCTION() void OnRep_Objectives();
};
