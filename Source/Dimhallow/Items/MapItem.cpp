#include "Items/MapItem.h"
#include "Map/FieldMapWidget.h"
#include "DimhallowCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AMapItem::AMapItem()
{
	// 서버에서 들고 있던 사람이 쓰러지거나 탈출하면 지도를 접습니다.
	PrimaryActorTick.bCanEverTick = true;

	InteractionText = NSLOCTEXT("Item", "PickupMap", "지도 줍기");
	DisplayName = NSLOCTEXT("Item", "Map", "지도");
	MapWidgetClass = UFieldMapWidget::StaticClass();
	static ConstructorHelpers::FObjectFinder<USoundBase> Unfold(TEXT("/Game/Audio/Items/Map_Open.Map_Open"));
	if (Unfold.Succeeded()) OpenSound = Unfold.Object;

	// 바닥과 손에는 접힌 종이 한 장으로 보입니다. 전용 모델이 생기면 블루프린트에서 바꿉니다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (Plane.Succeeded()) ItemMesh->SetStaticMesh(Plane.Object);
	ItemMesh->SetRelativeScale3D(FVector(0.24f, 0.2f, 1.0f));
	HeldOffset = FTransform(FRotator(0.0f, 0.0f, 70.0f), FVector(30.0f, 14.0f, -12.0f));
	// 손에 든 지도는 읽을 수 있게 눈앞 아래쪽에 세워 들고, 오른손이 종이 오른쪽 아래 모서리를 잡습니다.
	// 종이(평면)의 X는 화면 오른쪽, Y는 화면 아래, 앞면(Z)은 눈 쪽을 향하게 두고 윗부분을 조금 뒤로 눕힙니다.
	bFixedInView = true;
	const FQuat Facing = FTransform(FVector(0, 1, 0), FVector(0, 0, -1), FVector(-1, 0, 0), FVector::ZeroVector).GetRotation();
	// 윗부분이 눈에서 멀어지게 15도 눕힙니다
	HeldViewTransform = FTransform(FQuat(FVector::RightVector, FMath::DegreesToRadians(15.0f)) * Facing, FVector(45.0f, 0.0f, -6.0f));
	// 손목을 앞으로 펴서 엄지는 종이 모서리 앞에 걸치고, 나머지 손가락은 종이 뒤로 돌려 받칩니다
	HandGripPoint = FVector(16.5f, 8.0f, -1.0f);
	HandGripRotation = FRotator(20.0f, 0.0f, 285.0f);
	HandFingerCurl = -10.0f;
	HandThumbCurl = -10.0f;
	// 엄지 말고 네 손가락은 붙여 모읍니다
	HandFingerSpread = -12.0f;
	HandThumbRotation = FRotator(0.0f, 45.0f, 0.0f);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sheet(TEXT("/Game/UI/FieldMap/M_FieldMapSheet.M_FieldMapSheet"));
	if (Sheet.Succeeded())
	{
		SheetMaterial = Sheet.Object;
		// 손에 든 복사본은 이 기본값의 재질을 가져가므로, 기본값에도 종이 재질을 둡니다.
		ItemMesh->SetMaterial(0, SheetMaterial);
	}
	static ConstructorHelpers::FObjectFinder<UTexture2D> IconTexture(TEXT("/Game/UI/SilentFog/T_Icon_map.T_Icon_map"));
	if (IconTexture.Succeeded()) Icon = IconTexture.Object;
}

void AMapItem::BeginPlay()
{
	Super::BeginPlay();
	// 종이 재질. 들고 있는 사람의 컴퓨터에서는 여기에 실시간 지도를 그려 넣습니다.
	if (SheetMaterial && GetNetMode() != NM_DedicatedServer)
	{
		SheetMaterialInstance = UMaterialInstanceDynamic::Create(SheetMaterial, this);
		SheetMaterialInstance->SetScalarParameterValue(TEXT("Glow"), SheetGlow);
		ItemMesh->SetMaterial(0, SheetMaterialInstance);
		UnlitSheetMaterialInstance = UMaterialInstanceDynamic::Create(SheetMaterial, this);
		UnlitSheetMaterialInstance->SetScalarParameterValue(TEXT("Glow"), 0.0f);
	}
}

void AMapItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMapItem, bOpen);
}

FText AMapItem::GetSlotLabel() const
{
	return bOpen ? FText::Format(NSLOCTEXT("Item", "MapOpenLabel", "{0} (펼침)"), DisplayName) : DisplayName;
}

void AMapItem::StartUse()
{
	// 펼치고 접을 때는 물건 집는 소리를 내지 않습니다. 펼칠 때 나는 종이 소리는 UpdateSheet에서 냅니다.
	bOpen = !bOpen;
	UpdateSheet();
	ForceNetUpdate();
}

void AMapItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateSheetInHand(DeltaSeconds);
	UpdateSheetInOtherHand();
	// 펼친 지도를 보는 사람이 관전으로 바뀌어도 따라가게 합니다
	if (bOpen || MapWidget) UpdateSheet();
	if (!HasAuthority() || !bOpen) return;
	const ADimhallowCharacter* Character = Cast<ADimhallowCharacter>(Holder);
	if (!Character || Character->IsOutOfPlay())
	{
		bOpen = false;
		UpdateSheet();
		ForceNetUpdate();
	}
}

void AMapItem::ApplyHeldState()
{
	Super::ApplyHeldState();

	// 손에서 내려가거나 바닥에 놓이면 지도를 접습니다.
	if (HasAuthority() && bOpen && (!Holder || !bEquipped))
	{
		bOpen = false;
		ForceNetUpdate();
	}
	UpdateSheet();
}

void AMapItem::UpdateSheetInHand(float DeltaSeconds)
{
	// 손에 든 종이에는 들고 있는 사람의 컴퓨터에서만 실시간 지도를 그립니다. 나머지는 빈 종이로 보입니다.
	// 그 사람을 관전하는 사람 화면에도 같은 지도가 보입니다
	const ADimhallowCharacter* Viewed = Cast<ADimhallowCharacter>(Holder);
	const APlayerController* PC = Viewed ? Viewed->GetFirstPersonViewer() : nullptr;
	const bool bDraw = bEquipped && PC && SheetMaterialInstance && MapWidgetClass;
	if (!bDraw)
	{
		if (SheetTarget)
		{
			SheetMaterialInstance->ClearParameterValues();
			SheetMaterialInstance->SetScalarParameterValue(TEXT("Glow"), SheetGlow);
			SheetTarget = nullptr;
		}
		return;
	}
	SheetRefreshTimer -= DeltaSeconds;
	if (SheetTarget && SheetRefreshTimer > 0.0f) return;
	SheetRefreshTimer = SheetRefreshInterval;

	const FIntPoint Size(SheetResolution, FMath::RoundToInt(SheetResolution * UFieldMapWidget::DesignHeight / UFieldMapWidget::DesignWidth));
	if (!SheetWidget)
	{
		SheetWidget = CreateWidget<UFieldMapWidget>(const_cast<APlayerController*>(PC), MapWidgetClass);
		if (!SheetWidget) return;
		SheetWidget->SetDrawnOnItem(true);
	}
	if (!SheetRenderer) SheetRenderer = MakeShared<FWidgetRenderer>(true, true);
	if (!SheetTarget)
	{
		// 위젯은 sRGB 색으로 그려지므로, 읽을 때 다시 풀리도록 sRGB 형식으로 만듭니다. 아니면 색이 허옇게 바랩니다.
		SheetTarget = NewObject<UTextureRenderTarget2D>(this);
		SheetTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
		SheetTarget->ClearColor = FLinearColor::Transparent;
		SheetTarget->Filter = TF_Bilinear;
		SheetTarget->InitAutoFormat(Size.X, Size.Y);
		SheetTarget->UpdateResourceImmediate(true);
		SheetMaterialInstance->SetTextureParameterValue(TEXT("Sheet"), SheetTarget);
	}
	SheetWidget->Refresh();
	SheetRenderer->DrawWidget(SheetTarget, SheetWidget->TakeWidget(), FVector2D(Size), SheetRefreshInterval, false);

	// 1인칭 손에 보이는 것은 캐릭터가 만든 복사본이라, 그 메시에도 실시간 지도 재질을 씌웁니다.
	if (const ADimhallowCharacter* Character = Cast<ADimhallowCharacter>(Holder))
		if (UStaticMeshComponent* Held = Character->GetLocalHeldMesh())
			if (Held->GetStaticMesh() == ItemMesh->GetStaticMesh() && Held->GetMaterial(0) != SheetMaterialInstance) Held->SetMaterial(0, SheetMaterialInstance);
}

void AMapItem::UpdateSheetInOtherHand()
{
	// 다른 사람 손에 든 지도는 캐릭터가 기본 재질로 만든 복사본으로 보여서 그대로면 은은하게 빛납니다.
	// 어둠 속에서 다른 물건처럼 빛을 받는 곳만 보이게, 빛나지 않는 종이 재질로 바꿉니다.
	if (!bEquipped || !UnlitSheetMaterialInstance) return;
	const ADimhallowCharacter* Character = Cast<ADimhallowCharacter>(Holder);
	UStaticMeshComponent* Held = Character ? Character->GetThirdPersonHeldMesh() : nullptr;
	if (Held && Held->GetStaticMesh() == ItemMesh->GetStaticMesh() && Held->GetMaterial(0) != UnlitSheetMaterialInstance)
		Held->SetMaterial(0, UnlitSheetMaterialInstance);
}

void AMapItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SheetRenderer.Reset();
	SheetWidget = nullptr;
	if (MapWidget) MapWidget->RemoveFromParent();
	MapWidget = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AMapItem::OnRep_Open()
{
	UpdateSheet();
}

void AMapItem::UpdateSheet()
{
	// 지도 화면은 들고 있는 사람의 화면에만 뜹니다. 다른 사람에게는 손에 든 지도가 보입니다.
	// 그 사람을 관전하는 사람 화면에도 펼친 지도가 뜹니다
	const ADimhallowCharacter* Viewed = Cast<ADimhallowCharacter>(Holder);
	APlayerController* PC = Viewed ? Viewed->GetFirstPersonViewer() : nullptr;
	const bool bShow = bOpen && bEquipped && PC;
	if (MapWidget && MapWidget->GetOwningPlayer() != PC)
	{
		// 보는 사람이 바뀌면(관전 전환) 새 화면에 다시 만듭니다
		MapWidget->RemoveFromParent();
		MapWidget = nullptr;
	}
	if (!bShow)
	{
		if (MapWidget) MapWidget->RemoveFromParent();
		return;
	}
	if (!MapWidget && MapWidgetClass) MapWidget = CreateWidget<UFieldMapWidget>(PC, MapWidgetClass);
	if (!MapWidget) return;
	// 화면 입력은 막지 않아서, 보는 동안에도 좌클릭으로 접고 천천히 걸을 수 있습니다.
	MapWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!MapWidget->IsInViewport())
	{
		// the sheet rustles as it is unfolded; folding it away is silent
		if (OpenSound) UGameplayStatics::PlaySound2D(this, OpenSound);
		MapWidget->AddToPlayerScreen(MapWidgetZOrder);
	}
}
