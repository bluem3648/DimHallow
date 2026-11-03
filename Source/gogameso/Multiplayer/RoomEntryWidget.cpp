#include "RoomEntryWidget.h"
#include "SilentFogStyle.h"
#include "MultiplayerSessionSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Brushes/SlateColorBrush.h"

void URoomEntryWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SilentFog::ApplyTypography(WidgetTree);
    // 방 한 줄은 바탕 없이 두고, 마우스를 올리면 옅은 양피지색 바탕만 깝니다.
    FButtonStyle Style = JoinButton->GetStyle();
    Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
    Style.Disabled = Style.Normal;
    Style.Hovered = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.07f));
    Style.Pressed = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.14f));
    SilentFog::ApplyButtonSounds(Style);
    JoinButton->SetStyle(Style);
    HostNameText->SetFont(SilentFog::Font(15));
    HostNameText->SetColorAndOpacity(FLinearColor(0.90f, 0.88f, 0.82f));
    RoomCapacityText->SetFont(SilentFog::Font(14));
    RoomCapacityText->SetColorAndOpacity(SilentFog::Ember);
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
    // 들어갈 수 없는 방(가득 참 등)은 흐리게 보입니다.
    SetRenderOpacity(JoinButton->GetIsEnabled() ? 1.f : 0.45f);
}
void URoomEntryWidget::HandleJoin()
{
    // 검색 후 결과 순서가 바뀌어도 오래된 버튼으로 다른 방에 들어가지 않습니다.
    if (Sessions.IsValid() && Sessions->GetSearchRevision() == SearchRevision && !Sessions->IsBusy()) Sessions->JoinRoom(RoomIndex);
}
