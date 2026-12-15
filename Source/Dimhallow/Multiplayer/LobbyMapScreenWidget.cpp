#include "Multiplayer/LobbyMapScreenWidget.h"
#include "Multiplayer/LobbyMapMonitor.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Shop/RoomBank.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"

namespace
{
	/** Bright phosphor green of the old screen */
	const FLinearColor Phosphor(0.42f, 1.0f, 0.52f);
	/** Dim phosphor for secondary lines */
	const FLinearColor PhosphorDim(0.16f, 0.45f, 0.22f);
	/** Amber for prices and locks */
	const FLinearColor Amber(1.0f, 0.68f, 0.2f);
	/** Screen glass behind the text */
	const FLinearColor Glass(0.006f, 0.018f, 0.01f);
	/** Size the screen is laid out at; the world copy and the full screen copy are scaled from it */
	const FVector2D DesignSize(1024.0f, 768.0f);

	/** Name, description and picture of a map, from the loading screen list. Falls back to the map's file name */
	const FLoadingScreenMapInfo* FindLoadingInfo(const FString& PackageName)
	{
		return GetDefault<ULoadingScreenSettings>()->Maps.FindByPredicate([&PackageName](const FLoadingScreenMapInfo& Info)
		{
			return Info.Map.ToSoftObjectPath().GetLongPackageName() == PackageName;
		});
	}

	FText GetMapName(const FString& PackageName)
	{
		const FLoadingScreenMapInfo* Info = FindLoadingInfo(PackageName);
		return Info && !Info->DisplayName.IsEmpty() ? Info->DisplayName : FText::FromString(FPackageName::GetShortName(PackageName));
	}

	FText Money(int32 Amount)
	{
		return FText::Format(NSLOCTEXT("LobbyMap", "Money", "${0}"), FText::AsNumber(Amount));
	}
}

void ULobbyMapRowHandler::HandleClicked()
{
	if (ULobbyMapScreenWidget* Owner = Screen.Get()) Owner->ClickRow(Index);
}

void ULobbyMapScreenWidget::Setup(ALobbyMapMonitor* InMonitor, bool bInInteractive)
{
	Monitor = InMonitor;
	bInteractive = bInInteractive;
	SetIsFocusable(bInteractive);
}

TSharedRef<SWidget> ULobbyMapScreenWidget::RebuildWidget()
{
	// 화면 크기는 1024×768로 잡고, 월드 모니터와 전체 화면 둘 다 그 비율 그대로 늘리거나 줄입니다
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrush(FSlateColorBrush(bInteractive ? FLinearColor(0, 0, 0, 0.82f) : FLinearColor::Black));
	Backdrop->SetPadding(FMargin(bInteractive ? 40.0f : 0.0f));
	WidgetTree->RootWidget = Backdrop;

	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Backdrop->SetContent(Fit);
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>();
	Design->SetWidthOverride(DesignSize.X);
	Design->SetHeightOverride(DesignSize.Y);
	Fit->SetContent(Design);

	UBorder* Screen = WidgetTree->ConstructWidget<UBorder>();
	Screen->SetBrush(FSlateRoundedBoxBrush(Glass, 18.0f, PhosphorDim.CopyWithNewOpacity(0.6f), bInteractive ? 3.0f : 0.0f));
	Screen->SetPadding(FMargin(34.0f, 26.0f));
	Design->SetContent(Screen);

	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Screen->SetContent(Rows);
	auto MakeText = [this](int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(SilentFog::Font(Size));
		Text->SetColorAndOpacity(Color);
		return Text;
	};

	// 머리줄: 제목과 방 금고
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Header);
	UTextBlock* Title = MakeText(40, Phosphor);
	Title->SetText(NSLOCTEXT("LobbyMap", "Title", "행선지"));
	Header->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	MoneyText = MakeText(28, Amber);
	Header->AddChildToHorizontalBox(MoneyText)->SetVerticalAlignment(VAlign_Center);

	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>();
	Rule->SetBrush(FSlateColorBrush(PhosphorDim));
	Rule->SetPadding(FMargin(0.0f, 1.0f));
	Rows->AddChildToVerticalBox(Rule)->SetPadding(FMargin(0, 10, 0, 16));

	// 본문: 왼쪽 맵 목록, 오른쪽 고른 맵 설명
	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	List = WidgetTree->ConstructWidget<UScrollBox>();
	List->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	UHorizontalBoxSlot* ListSlot = Body->AddChildToHorizontalBox(List);
	{ FSlateChildSize Size(ESlateSizeRule::Fill); Size.Value = 0.42f; ListSlot->SetSize(Size); }
	ListSlot->SetPadding(FMargin(0, 0, 24, 0));

	UVerticalBox* Details = WidgetTree->ConstructWidget<UVerticalBox>();
	{ FSlateChildSize Size(ESlateSizeRule::Fill); Size.Value = 0.58f; Body->AddChildToHorizontalBox(Details)->SetSize(Size); }
	USizeBox* PictureBox = WidgetTree->ConstructWidget<USizeBox>();
	PictureBox->SetHeightOverride(290.0f);
	Details->AddChildToVerticalBox(PictureBox);
	UBorder* PictureFrame = WidgetTree->ConstructWidget<UBorder>();
	PictureFrame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.05f, 0.03f), 4.0f, PhosphorDim, 2.0f));
	PictureFrame->SetPadding(FMargin(4.0f));
	PictureBox->SetContent(PictureFrame);
	Picture = WidgetTree->ConstructWidget<UImage>();
	// 오래된 화면처럼 그림도 녹색으로 물듭니다
	Picture->SetColorAndOpacity(FLinearColor(0.55f, 1.0f, 0.62f));
	PictureFrame->SetContent(Picture);
	NameText = MakeText(36, Phosphor);
	Details->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0, 14, 0, 4));
	StatusText = MakeText(24, Amber);
	Details->AddChildToVerticalBox(StatusText);
	DescriptionText = MakeText(22, PhosphorDim);
	DescriptionText->SetAutoWrapText(true);
	Details->AddChildToVerticalBox(DescriptionText)->SetPadding(FMargin(0, 8, 0, 0));
	Details->AddChildToVerticalBox(WidgetTree->ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	ActionButton = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle ActionStyle;
	ActionStyle.Normal = FSlateRoundedBoxBrush(FLinearColor(0.03f, 0.12f, 0.05f), 4.0f, Phosphor, 2.0f);
	ActionStyle.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.3f, 0.12f), 4.0f, Phosphor, 2.0f);
	ActionStyle.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.12f, 0.45f, 0.18f), 4.0f, Phosphor, 2.0f);
	ActionStyle.Disabled = FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.05f, 0.03f), 4.0f, PhosphorDim, 1.0f);
	ActionStyle.NormalPadding = ActionStyle.PressedPadding = FMargin(16, 8);
	SilentFog::ApplyButtonSounds(ActionStyle);
	ActionButton->SetStyle(ActionStyle);
	ActionButton->OnClicked.AddDynamic(this, &ULobbyMapScreenWidget::HandleAction);
	ActionText = MakeText(26, Phosphor);
	ActionText->SetJustification(ETextJustify::Center);
	ActionButton->SetContent(ActionText);
	Details->AddChildToVerticalBox(ActionButton);

	HintText = MakeText(20, PhosphorDim);
	Rows->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0, 14, 0, 0));

	// 월드에 그려진 화면은 보기만 합니다. 조작은 들여다볼 때 뜨는 전체 화면에서만 받습니다
	if (!bInteractive) Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

	Refresh();
	return Super::RebuildWidget();
}

void ULobbyMapScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 방 금고는 클라이언트에 조금 늦게 도착할 수 있어서, 도착하면 그때 붙습니다
	if (!Bank.IsValid())
		if (ARoomBank* Found = ARoomBank::Find(this))
		{
			Bank = Found;
			BankHandle = Found->OnBankChanged.AddUObject(this, &ULobbyMapScreenWidget::Refresh);
			Refresh();
		}
	if (bDrawnLocked != IsLocked()) Refresh();
}

void ULobbyMapScreenWidget::NativeDestruct()
{
	if (ARoomBank* Found = Bank.Get()) Found->OnBankChanged.Remove(BankHandle);
	Bank.Reset();
	Super::NativeDestruct();
}

FReply ULobbyMapScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bInteractive && (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::E))
	{
		HandleLeave();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool ULobbyMapScreenWidget::IsLocalHost() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

bool ULobbyMapScreenWidget::IsLocked() const
{
	const ALobbyMapMonitor* Owner = Monitor.Get();
	return Owner && Owner->IsLocked();
}

void ULobbyMapScreenWidget::Refresh()
{
	if (!List) return;
	const ARoomBank* Room = Bank.Get();
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
	bDrawnLocked = IsLocked();
	MoneyText->SetText(Room ? FText::Format(NSLOCTEXT("LobbyMap", "Vault", "방 금고  {0}"), Money(Room->GetMoney())) : FText::GetEmpty());

	List->ClearChildren();
	RowHandlers.Reset();
	for (int32 Index = 0; Index < Maps.Num(); ++Index)
	{
		const FString Package = Maps[Index].GetPackageName();
		const bool bPicked = Package == Picked;
		const bool bUnlocked = Room ? Room->IsMapUnlocked(Package) : Maps[Index].UnlockPrice <= 0;
		const bool bShown = Index == ShownIndex || (ShownIndex == INDEX_NONE && bPicked);

		UButton* Row = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style;
		const FLinearColor Fill = bShown ? FLinearColor(0.06f, 0.22f, 0.09f) : FLinearColor::Transparent;
		Style.Normal = FSlateRoundedBoxBrush(Fill, 3.0f);
		Style.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.05f, 0.16f, 0.07f), 3.0f, PhosphorDim, 1.0f);
		Style.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.28f, 0.12f), 3.0f, Phosphor, 1.0f);
		Style.Disabled = Style.Normal;
		Style.NormalPadding = Style.PressedPadding = FMargin(12, 10);
		SilentFog::ApplyButtonSounds(Style);
		Row->SetStyle(Style);
		ULobbyMapRowHandler* Handler = NewObject<ULobbyMapRowHandler>(this);
		Handler->Screen = this;
		Handler->Index = Index;
		Row->OnClicked.AddDynamic(Handler, &ULobbyMapRowHandler::HandleClicked);
		RowHandlers.Add(Handler);

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Line);
		UTextBlock* Marker = WidgetTree->ConstructWidget<UTextBlock>();
		Marker->SetFont(SilentFog::Font(24));
		Marker->SetColorAndOpacity(Phosphor);
		Marker->SetText(FText::FromString(bPicked ? TEXT("> ") : TEXT("   ")));
		Line->AddChildToHorizontalBox(Marker);
		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>();
		Name->SetFont(SilentFog::Font(26));
		Name->SetColorAndOpacity(bUnlocked ? Phosphor : PhosphorDim);
		Name->SetText(GetMapName(Package));
		Line->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* State = WidgetTree->ConstructWidget<UTextBlock>();
		State->SetFont(SilentFog::Font(22));
		State->SetColorAndOpacity(bUnlocked ? PhosphorDim : Amber);
		State->SetText(bUnlocked ? FText::GetEmpty() : FText::Format(NSLOCTEXT("LobbyMap", "LockedRow", "잠김 {0}"), Money(Maps[Index].UnlockPrice)));
		Line->AddChildToHorizontalBox(State)->SetVerticalAlignment(VAlign_Center);
		List->AddChild(Row);
	}
	RefreshDetails();
}

void ULobbyMapScreenWidget::RefreshDetails()
{
	const ARoomBank* Room = Bank.Get();
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
	int32 Index = ShownIndex;
	if (!Maps.IsValidIndex(Index)) Index = Maps.IndexOfByPredicate([&Picked](const FSelectableMapInfo& Info) { return Info.GetPackageName() == Picked; });
	const FSelectableMapInfo* Shown = Maps.IsValidIndex(Index) ? &Maps[Index] : nullptr;
	const FString Package = Shown ? Shown->GetPackageName() : Picked;
	const FLoadingScreenMapInfo* Info = FindLoadingInfo(Package);
	const bool bUnlocked = Room ? Room->IsMapUnlocked(Package) : (!Shown || Shown->UnlockPrice <= 0);
	const bool bPicked = Package == Picked;
	const int32 Price = Shown ? Shown->UnlockPrice : 0;

	NameText->SetText(GetMapName(Package));
	DescriptionText->SetText(Info ? Info->Description : FText::GetEmpty());
	UTexture2D* Texture = Info ? Info->Image.LoadSynchronous() : nullptr;
	Picture->SetBrushFromTexture(Texture);
	Picture->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	if (bPicked) StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusPicked", "현재 행선지"));
	else if (!bUnlocked) StatusText->SetText(FText::Format(NSLOCTEXT("LobbyMap", "StatusLocked", "잠김 · 해금 {0}"), Money(Price)));
	else if (Price <= 0) StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusFree", "기본 맵"));
	else StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusUnlocked", "해금됨"));

	// 버튼: 잠긴 맵은 해금(두 번 눌러야 돈이 나갑니다), 열린 맵은 행선지로 정하기
	const bool bHost = IsLocalHost();
	const bool bLocked = IsLocked();
	if (!bUnlocked)
	{
		const bool bAfford = Room && Room->CanAfford(Price);
		ActionText->SetText(!bAfford ? FText::Format(NSLOCTEXT("LobbyMap", "CannotAfford", "돈이 모자랍니다 ({0})"), Money(Price))
			: bConfirmUnlock ? FText::Format(NSLOCTEXT("LobbyMap", "ConfirmUnlock", "한 번 더 눌러 해금 ({0})"), Money(Price))
			: FText::Format(NSLOCTEXT("LobbyMap", "Unlock", "해금하기 ({0})"), Money(Price)));
		ActionButton->SetIsEnabled(bInteractive && bHost && !bLocked && bAfford);
	}
	else
	{
		ActionText->SetText(bPicked ? NSLOCTEXT("LobbyMap", "Picked", "이 맵으로 출발합니다") : NSLOCTEXT("LobbyMap", "Pick", "이 맵으로 정하기"));
		ActionButton->SetIsEnabled(bInteractive && bHost && !bLocked && !bPicked);
	}
	ActionButton->SetVisibility(bInteractive ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	if (bLocked) HintText->SetText(NSLOCTEXT("LobbyMap", "HintLocked", "출발했습니다"));
	else if (!bInteractive) HintText->SetText(NSLOCTEXT("LobbyMap", "HintWorld", "방장이 행선지를 고릅니다"));
	else if (bHost) HintText->SetText(NSLOCTEXT("LobbyMap", "HintHost", "클릭: 고르기      ESC · E: 나가기"));
	else HintText->SetText(NSLOCTEXT("LobbyMap", "HintGuest", "행선지는 방장만 바꿀 수 있습니다      ESC · E: 나가기"));
}

void ULobbyMapScreenWidget::ClickRow(int32 Index)
{
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	if (!bInteractive || !Maps.IsValidIndex(Index)) return;
	if (Index != ShownIndex) bConfirmUnlock = false;
	ShownIndex = Index;
	// 방장은 열린 맵을 누르면 바로 행선지로 정합니다. 잠긴 맵은 설명만 보여 주고, 해금은 버튼으로 합니다
	ARoomBank* Room = Bank.Get();
	if (Room && IsLocalHost() && !IsLocked() && Room->IsMapUnlocked(Maps[Index].GetPackageName()))
		Room->TrySelectMap(Maps[Index].GetPackageName());
	Refresh();
}

void ULobbyMapScreenWidget::HandleAction()
{
	ARoomBank* Room = Bank.Get();
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : FString();
	const int32 Index = Maps.IsValidIndex(ShownIndex) ? ShownIndex
		: Maps.IndexOfByPredicate([&Picked](const FSelectableMapInfo& Info) { return Info.GetPackageName() == Picked; });
	if (!Room || !Maps.IsValidIndex(Index) || !IsLocalHost() || IsLocked()) return;
	const FString Package = Maps[Index].GetPackageName();
	if (!Room->IsMapUnlocked(Package))
	{
		// 돈이 나가는 일이라 한 번 더 눌러야 해금합니다
		if (!bConfirmUnlock) { bConfirmUnlock = true; RefreshDetails(); return; }
		bConfirmUnlock = false;
		if (Room->TryUnlockMap(Package)) Room->TrySelectMap(Package);
	}
	else Room->TrySelectMap(Package);
	Refresh();
}

void ULobbyMapScreenWidget::HandleLeave()
{
	if (ALobbyMapMonitor* Owner = Monitor.Get()) Owner->EndLocalUse();
}
