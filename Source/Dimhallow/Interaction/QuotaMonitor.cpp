#include "Interaction/QuotaMonitor.h"
#include "Interaction/QuotaScreenWidget.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AQuotaMonitor::AQuotaMonitor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 로비 맵 선택 모니터와 같은 낡은 CRT
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MonitorMesh(TEXT("/Game/MapGen/Lobby/MapMonitor/SM_MapMonitor.SM_MapMonitor"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	if (MonitorMesh.Succeeded()) Body->SetStaticMesh(MonitorMesh.Object);
	Body->SetCollisionProfileName(TEXT("BlockAll"));

	Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
	Screen->SetupAttachment(Root);
	Screen->SetWidgetSpace(EWidgetSpace::World);
	Screen->SetWidgetClass(UQuotaScreenWidget::StaticClass());
	Screen->SetDrawSize(UQuotaScreenWidget::DrawSize);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(0.45f, 1.0f, 0.55f));
	Glow->SetCastShadows(false);
}

void AQuotaMonitor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// 모델은 가운데가 원점이라 받침 위로 반 키만큼 올립니다
	const FBoxSphereBounds Bounds = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(40.0f), 40.0f);
	const FVector Centre(0.0f, 0.0f, StandHeight + (Bounds.BoxExtent.Z - Bounds.Origin.Z) * MonitorScale);
	Body->SetRelativeTransform(FTransform(FRotator(0.0f, MonitorYaw, 0.0f), Centre, FVector(MonitorScale)));
	// 위젯 판은 +X를 보므로 유리 바로 앞에 세웁니다
	const FVector GlassSpot = Centre + ScreenOffset * MonitorScale;
	Screen->SetRelativeLocationAndRotation(GlassSpot, FRotator::ZeroRotator);
	Screen->SetRelativeScale3D(FVector(1.0f, ScreenSize.X * MonitorScale / UQuotaScreenWidget::DrawSize.X, ScreenSize.Y * MonitorScale / UQuotaScreenWidget::DrawSize.Y));
	Screen->SetTintColorAndOpacity(FLinearColor(ScreenBrightness, ScreenBrightness, ScreenBrightness, 1.0f));
	Glow->SetRelativeLocation(GlassSpot + FVector(30.0f, 0.0f, 0.0f));
	Glow->SetIntensity(GlowIntensity);
	Glow->SetAttenuationRadius(GlowRadius);
}
