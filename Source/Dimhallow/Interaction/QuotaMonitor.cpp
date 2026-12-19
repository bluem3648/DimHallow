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

	// 쉘터 전용 낡은 제어 콘솔 (로비 맵 모니터와는 다른 메시)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MonitorMesh(TEXT("/Game/Interaction/QuotaTerminal/SM_QuotaTerminal.SM_QuotaTerminal"));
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
	// 모델은 받침 바닥이 원점이라 작업대 윗면에 그대로 올립니다
	const FVector Foot(0.0f, 0.0f, StandHeight);
	const FRotator Turn(0.0f, MonitorYaw, 0.0f);
	Body->SetRelativeTransform(FTransform(Turn, Foot, FVector(MonitorScale)));
	// 위젯 판은 +X를 보므로 뒤로 기운 유리 바로 앞에 같은 각도로 세웁니다
	const FVector Glass = Foot + Turn.RotateVector(ScreenOffset * MonitorScale);
	const FRotator GlassRotation(ScreenPitch, MonitorYaw, 0.0f);
	Screen->SetRelativeLocationAndRotation(Glass, GlassRotation);
	Screen->SetRelativeScale3D(FVector(1.0f, ScreenSize.X * MonitorScale / UQuotaScreenWidget::DrawSize.X, ScreenSize.Y * MonitorScale / UQuotaScreenWidget::DrawSize.Y));
	Screen->SetTintColorAndOpacity(FLinearColor(ScreenBrightness, ScreenBrightness, ScreenBrightness, 1.0f));
	Glow->SetRelativeLocation(Glass + GlassRotation.Vector() * 30.0f);
	Glow->SetIntensity(GlowIntensity);
	Glow->SetAttenuationRadius(GlowRadius);
}
