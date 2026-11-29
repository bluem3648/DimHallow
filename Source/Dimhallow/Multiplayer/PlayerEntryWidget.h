#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerEntryWidget.generated.h"
class UTextBlock;

UCLASS(Abstract, Blueprintable)
class DIMHALLOW_API UPlayerEntryWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Setup(const FString& Name, bool bIsHost, bool bIsLocalPlayer);
protected:
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;
    // 배지 문구/색상/배치는 WBP_PlayerEntry의 Designer에서 직접 바꿉니다.
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> HostBadgeText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> LocalBadgeText;
};
