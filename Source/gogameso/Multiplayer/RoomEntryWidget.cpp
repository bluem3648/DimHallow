#include "RoomEntryWidget.h"
#include "SilentFogStyle.h"
#include "MultiplayerSessionSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void URoomEntryWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SilentFog::ApplyTypography(WidgetTree);
    JoinButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleJoin);
}
void URoomEntryWidget::Setup(UMultiplayerSessionSubsystem* InSessions, int32 InIndex, int32 InRevision)
{
    Sessions = InSessions;
    RoomIndex = InIndex;
    SearchRevision = InRevision;
    if (Sessions.IsValid() && Sessions->GetRooms().IsValidIndex(RoomIndex))
    {
        const auto& Room = Sessions->GetRooms()[RoomIndex];
        HostNameText->SetText(FText::FromString(Room.Host));
        FFormatNamedArguments Args;
        Args.Add(TEXT("Count"), Room.Players);
        Args.Add(TEXT("Capacity"), Room.Capacity);
        RoomCapacityText->SetText(FText::Format(CapacityFormat, Args));
    }
    RefreshAvailability();
}
void URoomEntryWidget::RefreshAvailability()
{
    const bool bValid = Sessions.IsValid() && !Sessions->IsBusy() && !Sessions->IsInRoom()
        && Sessions->GetSearchRevision() == SearchRevision && Sessions->GetRooms().IsValidIndex(RoomIndex);
    JoinButton->SetIsEnabled(bValid && Sessions->GetRooms()[RoomIndex].Players < Sessions->GetRooms()[RoomIndex].Capacity);
}
void URoomEntryWidget::HandleJoin()
{
    // 검색 후 결과 순서가 바뀌어도 오래된 버튼으로 다른 방에 들어가지 않습니다.
    if (Sessions.IsValid() && Sessions->GetSearchRevision() == SearchRevision && !Sessions->IsBusy()) Sessions->JoinRoom(RoomIndex);
}
