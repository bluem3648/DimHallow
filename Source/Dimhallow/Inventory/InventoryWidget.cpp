#include "Inventory/InventoryWidget.h"
#include "SilentFogStyle.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Inventory/InventoryComponent.h"
#include "DimhallowCharacter.h"
#include "Items/ShotgunItem.h"
#include "Items/FlashlightItem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Brushes/SlateRoundedBoxBrush.h"

void UInventoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 로비에서는 인벤토리를 쓰지 않습니다. 상점에서 산 아이템은 화면 위쪽의 구매 목록에 보입니다.
	const auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	const APawn* Pawn = GetOwningPlayerPawn();
	// 탈출했거나 죽어서 다른 사람을 관전하는 동안에도 인벤토리 칸을 숨깁니다.
	const auto* Player = Cast<ADimhallowCharacter>(Pawn);
	const bool bSpectating = Player && (Player->HasEscaped() || Player->IsDead());
	SlotBox->SetVisibility(bSpectating || (Sessions && Sessions->IsLobbyWorld()) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	const UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	// 관전 중이거나 폰이 아직 없으면 빈 칸을 유지합니다.
	if (!Inventory)
	{
		if (SlotBox) SlotBox->ClearChildren();
		Cells.Reset(); CellWidgets.Reset();
		return;
	}

	if (Cells.Num() != Inventory->MaxSlots)
	{
		BuildCells(Inventory->MaxSlots);
	}

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const FSlotCell& Cell = Cells[Index];
		Cell.Outline->SetBrush(FSlateRoundedBoxBrush(CellColor, 2.0f,
			Inventory->IsSlotSelected(Index) ? SelectedOutlineColor : OutlineColor, OutlineThickness));

		// 이미지가 있는 아이템은 이미지를, 없으면 이름을 칸 안에 표시합니다.
		UTexture2D* IconTexture = Inventory->GetSlotIcon(Index);
		if (IconTexture)
		{
			Cell.Icon->SetBrushFromTexture(IconTexture);
		}
		Cell.Icon->SetVisibility(IconTexture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Cell.Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (const auto* Shotgun = Cast<AShotgunItem>(Inventory->GetSlotItem(Index)))
			Cell.Label->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Shotgun->GetLoadedShells(), Inventory->GetReserveShells())));
		else if (const auto* Flashlight = Cast<AFlashlightItem>(Inventory->GetSlotItem(Index)))
			Cell.Label->SetText(FText::FromString(Flashlight->IsOn() ? TEXT("ON") : TEXT("OFF")));
		else Cell.Label->SetText(Inventory->GetSlotItemLabel(Index));
	}
}

void UInventoryWidget::BuildCells(int32 SlotCount)
{
	SlotBox->ClearChildren();
	Cells.Reset();
	CellWidgets.Reset();

	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		FSlotCell Cell;

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* ColumnSlot = SlotBox->AddChildToHorizontalBox(Column);
		ColumnSlot->SetPadding(FMargin(Index == 0 ? 0.0f : CellSpacing * 0.5f, 0.0f, Index == SlotCount - 1 ? 0.0f : CellSpacing * 0.5f, 0.0f));

		UTextBlock* Number = WidgetTree->ConstructWidget<UTextBlock>();
		Number->SetText(FText::AsNumber(Index + 1));
		FSlateFontInfo NumberFont = SilentFog::Font(NumberFontSize);
		NumberFont.Size = NumberFontSize;
		Number->SetFont(NumberFont);
		Number->SetJustification(ETextJustify::Left);

		// 크기를 고정해 내용과 관계없이 칸이 정사각형으로 유지됩니다.
		USizeBox* Square = WidgetTree->ConstructWidget<USizeBox>();
		Square->SetWidthOverride(CellSize);
		Square->SetHeightOverride(CellSize);
		Column->AddChildToVerticalBox(Square)->SetHorizontalAlignment(HAlign_Center);

		// 바깥 테두리 색이 외곽선이 되고, 안쪽 테두리가 칸 배경입니다.
		Cell.Outline = WidgetTree->ConstructWidget<UBorder>();
		Cell.Outline->SetPadding(FMargin(OutlineThickness));
		Cell.Outline->SetBrush(FSlateRoundedBoxBrush(CellColor, 2.0f, OutlineColor, OutlineThickness));
		Square->SetContent(Cell.Outline);

		UBorder* Fill = WidgetTree->ConstructWidget<UBorder>();
		Fill->SetPadding(FMargin(CellPadding));
		Fill->SetBrushColor(FLinearColor::Transparent);
		Cell.Outline->SetContent(Fill);

		UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>();
		Fill->SetContent(Content);

		Cell.Icon = WidgetTree->ConstructWidget<UImage>();
		UScaleBox* IconFit = WidgetTree->ConstructWidget<UScaleBox>();
		IconFit->SetStretch(EStretch::ScaleToFit); IconFit->SetContent(Cell.Icon);
		UOverlaySlot* IconSlot = Content->AddChildToOverlay(IconFit);
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
		IconSlot->SetPadding(FMargin(0, 12, 0, 24));

		/** The reference puts the slot number inside the top-left corner. */
		auto* NumberSlot = Content->AddChildToOverlay(Number);
		NumberSlot->SetHorizontalAlignment(HAlign_Left); NumberSlot->SetVerticalAlignment(VAlign_Top);
		Number->SetColorAndOpacity(SilentFog::Ivory);
		Cell.Icon->SetColorAndOpacity(FLinearColor(0.91f, 0.90f, 0.83f));

		// Keep names and ammo readable below the icon, scaling long captions to one line.
		UScaleBox* LabelFit = WidgetTree->ConstructWidget<UScaleBox>();
		LabelFit->SetStretch(EStretch::ScaleToFit);
		LabelFit->SetStretchDirection(EStretchDirection::DownOnly);
		USizeBox* CaptionSize = WidgetTree->ConstructWidget<USizeBox>();
		CaptionSize->SetWidthOverride(CellSize - CellPadding * 2 - OutlineThickness * 2); CaptionSize->SetHeightOverride(24);
		CaptionSize->SetContent(LabelFit);
		UOverlaySlot* LabelSlot = Content->AddChildToOverlay(CaptionSize);
		LabelSlot->SetHorizontalAlignment(HAlign_Right);
		LabelSlot->SetVerticalAlignment(VAlign_Bottom);

		Cell.Label = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo LabelFont = SilentFog::Font(LabelFontSize);
		LabelFont.Size = LabelFontSize;
		Cell.Label->SetFont(LabelFont);
		Cell.Label->SetColorAndOpacity(SilentFog::Ivory);
		Cell.Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f));
		Cell.Label->SetShadowOffset(FVector2D(1, 1));
		Cell.Label->SetJustification(ETextJustify::Right);
		Cell.Label->SetWrapTextAt(0);
		LabelFit->SetContent(Cell.Label);

		CellWidgets.Append({ Column, Number, Square, Cell.Outline, Fill, Content, Cell.Icon, IconFit, CaptionSize, LabelFit, Cell.Label });
		Cells.Add(Cell);
	}
}
