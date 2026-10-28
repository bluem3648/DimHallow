#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoundState.generated.h"

UENUM(BlueprintType)
enum class ERoundOutcome : uint8 { Playing, Victory, Defeat };

// 서버가 한 판의 결과를 한 번 확정합니다. 맵 재생성 시 모든 상태도 초기화됩니다.
UCLASS()
class GOGAMESO_API ARoundState : public AActor
{
    GENERATED_BODY()
public:
    ARoundState();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static ARoundState* Find(const UWorld* World);
    static bool IsPlaying(const UWorld* World);
    void Evaluate();
    UPROPERTY(Replicated, BlueprintReadOnly) ERoundOutcome Outcome = ERoundOutcome::Playing;
    UPROPERTY(Replicated, BlueprintReadOnly) double ReturnAt = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 EscapedCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 PlayerCount = 0;
private:
    bool bReturnRequested = false;
    float StartupSeconds = 0;
};
