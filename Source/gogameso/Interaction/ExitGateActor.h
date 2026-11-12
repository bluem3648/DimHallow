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
    virtual void BeginPlay() override;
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
    UFUNCTION(BlueprintPure, Category="Escape") int32 GetDownedPlayers() const { return DownedPlayers; }
    // 아무도 탈출하지 못한 채 남은 플레이어가 전부 기절하면 패배입니다. 한 명이라도 탈출했으면 승리로 봅니다.
    UFUNCTION(BlueprintPure, Category="Escape") bool IsTeamWiped() const { return TotalPlayers > 0 && EscapedPlayers == 0 && DownedPlayers == TotalPlayers; }
protected:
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
    /** Unlock state this machine last showed, so the sound plays once per unlock and not for players joining later. */
    bool bShownUnlocked = false;
    UFUNCTION() void OnRep_Objectives();
};
