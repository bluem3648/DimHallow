#include "PlayerEntryWidget.h"
#include "SilentFogStyle.h"
#include "Components/TextBlock.h"
void UPlayerEntryWidget::Setup(const FString& Name, bool bIsHost, bool bIsLocalPlayer)
{
    SilentFog::ApplyTypography(WidgetTree);
    PlayerNameText->SetText(FText::FromString(Name));
    HostBadgeText->SetVisibility(bIsHost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    LocalBadgeText->SetVisibility(bIsLocalPlayer ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
