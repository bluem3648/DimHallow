// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/BoughtItemTable.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/ScaleBox.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

void UTableNameWidget::SetName(const FString& Name)
{
	PendingName = Name;
	if (NameText) NameText->SetText(FText::FromString(Name));
}

TSharedRef<SWidget> UTableNameWidget::RebuildWidget()
{
	// 나무에 칠한 글씨처럼 어둡고 따뜻한 색으로, 한글 이름도 보이도록 UI 한글 글꼴을 씁니다.
	// 이 글씨는 조명을 받지 않아서, 크림색 판 위에 먹으로 쓴 것처럼 거의 검게 칠합니다. 긴 이름은 판에 맞게 줄입니다
	auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	NameText = WidgetTree->ConstructWidget<UTextBlock>();
	NameText->SetFont(SilentFog::Font(44));
	NameText->SetColorAndOpacity(FLinearColor(0.004f, 0.003f, 0.002f, 1.0f));
	NameText->SetJustification(ETextJustify::Center);
	NameText->SetText(FText::FromString(PendingName));
	Fit->SetContent(NameText);
	WidgetTree->RootWidget = Fit;
	return Super::RebuildWidget();
}

ABoughtItemTable::ABoughtItemTable()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	TableMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TableMesh"));
	TableMesh->SetupAttachment(Root);
	TableMesh->SetCollisionProfileName(TEXT("BlockAll"));
	TableMesh->bReceivesDecals = false;

	NamePlate = CreateDefaultSubobject<UWidgetComponent>(TEXT("NamePlate"));
	NamePlate->SetupAttachment(Root);
	NamePlate->SetWidgetSpace(EWidgetSpace::World);
	NamePlate->SetWidgetClass(UTableNameWidget::StaticClass());
	NamePlate->SetDrawSize(FVector2D(560.0f, 64.0f));
	NamePlate->SetPivot(FVector2D(0.5f, 0.5f));
	NamePlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NamePlate->SetCastShadow(false);

	// 이름 뒤에 덧댄 크림색 페인트 판. 조명을 받아서 어두운 글씨가 판 위에 칠해진 것처럼 보입니다
	PlateBoard = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlateBoard"));
	PlateBoard->SetupAttachment(Root);
	PlateBoard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateBoard->bReceivesDecals = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) PlateBoard->SetStaticMesh(Cube.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Game/MapGen/Materials/Instances/MI_Lib_PaintCream.MI_Lib_PaintCream"));
	if (Paint.Succeeded()) PlateMaterial = Paint.Object;
}

void ABoughtItemTable::Setup(UStaticMesh* InMesh, const FVector& InScale, const FString& InOwnerName)
{
	if (!HasAuthority()) return;
	Mesh = InMesh;
	Scale = InScale;
	OwnerName = InOwnerName;
	OnRep_Setup();
	ForceNetUpdate();
}

void ABoughtItemTable::OnRep_Setup()
{
	TableMesh->SetStaticMesh(Mesh);
	TableMesh->SetRelativeScale3D(Scale);
	if (!Mesh) return;

	// 테이블 앞(-Y, 플레이어 쪽) 가장자리 가운데, 상판 바로 아래 가로대에 이름을 붙입니다
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const FVector Center = Bounds.Origin * Scale;
	const FVector Half = Bounds.BoxExtent * Scale;
	const FVector PlateCenter(Center.X, Center.Y - Half.Y - PlateSize.Y * 0.5f, Center.Z + Half.Z - NameDrop);
	PlateBoard->SetRelativeLocation(PlateCenter);
	PlateBoard->SetRelativeScale3D(PlateSize / 100.0f);
	if (PlateMaterial) PlateBoard->SetMaterial(0, PlateMaterial);
	// 글자는 판 앞면에 거의 붙여서, 판 안쪽 여백만큼 작게 씁니다
	NamePlate->SetRelativeLocation(PlateCenter - FVector(0.0f, PlateSize.Y * 0.5f + 0.2f, 0.0f));
	NamePlate->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	NamePlate->SetRelativeScale3D(FVector(NameScale));
	NamePlate->SetDrawSize(FVector2D(FMath::Max(PlateSize.X - 8.0f, 1.0f), FMath::Max(PlateSize.Z - 3.0f, 1.0f)) / NameScale);
	if (UTableNameWidget* Name = Cast<UTableNameWidget>(NamePlate->GetUserWidgetObject()))
	{
		Name->SetName(OwnerName);
	}
	else if (GetNetMode() != NM_DedicatedServer)
	{
		// 위젯이 아직 만들어지지 않았으면 다음 틱에 다시 넣습니다
		GetWorldTimerManager().SetTimerForNextTick(this, &ABoughtItemTable::OnRep_Setup);
	}
}

void ABoughtItemTable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABoughtItemTable, Mesh);
	DOREPLIFETIME(ABoughtItemTable, Scale);
	DOREPLIFETIME(ABoughtItemTable, OwnerName);
}
