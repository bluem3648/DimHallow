#include "Interaction/QuotaMonitor.h"
#include "Interaction/QuotaScreenWidget.h"
#include "Components/RectLightComponent.h"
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

	// 쉘터 벽에 거는 지휘소식 상황판
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MonitorMesh(TEXT("/Game/Interaction/QuotaBoard/SM_QuotaBoard.SM_QuotaBoard"));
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

	Glow = CreateDefaultSubobject<URectLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(1.0f, 0.86f, 0.66f));
	Glow->SetCastShadows(false);
	Glow->SetBarnDoorAngle(55.0f);
	Glow->SetBarnDoorLength(8.0f);
}

void AQuotaMonitor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// 액터는 벽 앞 바닥에 서고, 모델 원점(캐비닛 아래 끝 뒷면)을 벽에 붙여 MountHeight만큼 올립니다
	const FVector Foot(0.0f, 0.0f, MountHeight);
	const FRotator Turn(0.0f, MonitorYaw, 0.0f);
	Body->SetRelativeTransform(FTransform(Turn, Foot, FVector(MonitorScale)));
	// 위젯 판은 +X를 보므로 유리 바로 앞에 같은 각도로 세웁니다
	const FVector GlassSpot = Foot + Turn.RotateVector(ScreenOffset * MonitorScale);
	const FRotator GlassRotation(ScreenPitch, MonitorYaw, 0.0f);
	Screen->SetRelativeLocationAndRotation(GlassSpot, GlassRotation);
	Screen->SetRelativeScale3D(FVector(1.0f, ScreenSize.X * MonitorScale / UQuotaScreenWidget::DrawSize.X, ScreenSize.Y * MonitorScale / UQuotaScreenWidget::DrawSize.Y));
	Screen->SetTintColorAndOpacity(FLinearColor(ScreenBrightness, ScreenBrightness, ScreenBrightness, 1.0f));
	// 차양 아래 형광등 줄에서 수직 아래쪽(유리와 콘솔)으로만 부드럽게 비춥니다 (천장에 빛이 새지 않도록 -90도)
	Glow->SetRelativeLocationAndRotation(Foot + Turn.RotateVector(GlowOffset * MonitorScale), FRotator(-90.0f, MonitorYaw, 0.0f));
	Glow->SetSourceWidth(240.0f * MonitorScale);
	Glow->SetSourceHeight(6.0f * MonitorScale);
	Glow->SetIntensity(GlowIntensity);
	Glow->SetAttenuationRadius(GlowRadius);
}
