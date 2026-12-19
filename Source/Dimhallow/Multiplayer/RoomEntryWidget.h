#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RoomEntryWidget.generated.h"
class UButton;
class UTextBlock;
class UMultiplayerSessionSubsystem;

UCLASS(Abstract, Blueprintable)
class DIMHALLOW_API URoomEntryWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Setup(UMultiplayerSessionSubsystem* InSessions, int32 InIndex, int32 InRevision);
    void RefreshAvailability();
protected:
    virtual void NativeConstruct() override;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> JoinButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> HostNameText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> RoomCapacityText;
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText CapacityFormat = NSLOCTEXT("LobbyUI", "RoomCapacity", "{Count}/{Capacity}명");
private:
    TWeakObjectPtr<UMultiplayerSessionSubsystem> Sessions;
    int32 RoomIndex = INDEX_NONE;
    int32 SearchRevision = INDEX_NONE;
    UFUNCTION() void HandleJoin();
};
