#include "Interaction/CommissionTerminal.h"
#include "Match/RoundState.h"
#include "Interaction/CommissionScreenWidget.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Size the screen widget is laid out at */
	const FVector2D ScreenDrawSize(1024.0f, 768.0f);
}

ACommissionTerminal::ACommissionTerminal()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	// 정적 레벨 액터라 서버와 클라이언트 모두에 똑같이 있습니다. 수주 요청은 플레이어 컨트롤러로 보냅니다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 받침은 맵에 이미 있는 나무 상자 두 개를 쌓은 것입니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrateMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_Crate_B.SM_Prop_Crate_B"));
	auto MakeCrate = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Crate = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Crate->SetupAttachment(Root);
		Crate->SetStaticMesh(Mesh);
		Crate->SetCollisionProfileName(TEXT("BlockAll"));
		return Crate;
	};
	StandLower = MakeCrate(TEXT("StandLower"), CrateMesh.Object);
	StandUpper = MakeCrate(TEXT("StandUpper"), CrateMesh.Object);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> MonitorMesh(TEXT("/Game/MapGen/Lobby/MapMonitor/SM_MapMonitor.SM_MapMonitor"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	if (MonitorMesh.Succeeded()) Body->SetStaticMesh(MonitorMesh.Object);
	// 몸통이 상호작용 선(Visibility)을 받아서 E로 들여다봅니다
	Body->SetCollisionProfileName(TEXT("BlockAll"));

	Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
	Screen->SetupAttachment(Root);
	Screen->SetWidgetSpace(EWidgetSpace::World);
	Screen->SetWidgetClass(UCommissionScreenWidget::StaticClass());
	Screen->SetDrawSize(ScreenDrawSize);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

	ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ViewCamera"));
	ViewCamera->SetupAttachment(Root);
	ViewCamera->SetFieldOfView(70.0f);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(0.45f, 1.0f, 0.55f));
	Glow->SetCastShadows(false);
}

void ACommissionTerminal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const float CrateHeight = StandHeight * 0.5f;
	const float CrateScale = CrateHeight / 46.0f;
	StandLower->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(1.0f, 1.0f, CrateScale)));
	StandUpper->SetRelativeTransform(FTransform(FRotator(0.0f, 9.0f, 0.0f), FVector(2.0f, -3.0f, CrateHeight), FVector(0.9f, 0.9f, CrateScale)));

	// 모델은 가운데가 원점이라 받침 위로 반 키만큼 올립니다
	const FBoxSphereBounds Bounds = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(40.0f), 40.0f);
	const FVector Centre(0.0f, 0.0f, StandHeight + (Bounds.BoxExtent.Z - Bounds.Origin.Z) * MonitorScale);
	Body->SetRelativeTransform(FTransform(FRotator(0.0f, MonitorYaw, 0.0f), Centre, FVector(MonitorScale)));

	// 화면은 위젯 판이 +X를 보므로 유리 바로 앞에 세웁니다
	const FVector GlassSpot = Centre + ScreenOffset * MonitorScale;
	Screen->SetRelativeLocationAndRotation(GlassSpot, FRotator::ZeroRotator);
	Screen->SetRelativeScale3D(FVector(1.0f, ScreenSize.X * MonitorScale / ScreenDrawSize.X, ScreenSize.Y * MonitorScale / ScreenDrawSize.Y));
	ViewCamera->SetRelativeLocationAndRotation(GlassSpot + FVector(ViewDistance, 0.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f));
	Glow->SetRelativeLocation(GlassSpot + FVector(30.0f, 0.0f, 0.0f));
	Screen->SetTintColorAndOpacity(FLinearColor(ScreenBrightness, ScreenBrightness, ScreenBrightness, 1.0f));
	Glow->SetIntensity(GlowIntensity);
	Glow->SetAttenuationRadius(GlowRadius);
}

void ACommissionTerminal::BeginPlay()
{
	Super::BeginPlay();
	if (UCommissionScreenWidget* Widget = Cast<UCommissionScreenWidget>(Screen->GetUserWidgetObject())) Widget->Setup(this, false);
}

bool ACommissionTerminal::IsLocked() const
{
	return !ARoundState::IsPlaying(GetWorld());
}

FText ACommissionTerminal::GetInteractionText_Implementation() const
{
	return IsLocked() ? NSLOCTEXT("Commission", "Closed", "의뢰 단말기") : NSLOCTEXT("Commission", "Prompt", "의뢰 보기");
}

void ACommissionTerminal::BeginLocalUse(ADimhallowCharacter* User)
{
	APlayerController* PC = User ? Cast<APlayerController>(User->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || IsInUse() || IsLocked()) return;
	UsingCharacter = User;

	// 시점을 화면 앞으로 옮기고, 같은 화면을 전체 크기로 띄워 마우스로 고릅니다. 누구나 수주하고 포기할 수 있습니다
	PC->SetViewTargetWithBlend(this, ViewBlendTime, VTBlend_Cubic);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	FullScreen = CreateWidget<UCommissionScreenWidget>(PC, UCommissionScreenWidget::StaticClass());
	FullScreen->Setup(this, true);
	FullScreen->AddToViewport(50);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(FullScreen->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	UE_LOG(LogDimhallow, Log, TEXT("[Commission] %s looks into the commission terminal"), *User->GetName());
}

void ACommissionTerminal::EndLocalUse()
{
	ADimhallowCharacter* User = UsingCharacter.Get();
	UsingCharacter.Reset();
	if (FullScreen)
	{
		FullScreen->RemoveFromParent();
		FullScreen = nullptr;
	}
	APlayerController* PC = User ? Cast<APlayerController>(User->GetController()) : nullptr;
	if (!PC) return;
	PC->SetViewTargetWithBlend(User, ViewBlendTime, VTBlend_Cubic);
	PC->SetIgnoreMoveInput(false);
	PC->SetIgnoreLookInput(false);
	PC->SetInputMode(FInputModeGameOnly());
	PC->SetShowMouseCursor(false);
}

void ACommissionTerminal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FullScreen) return;
	// 판이 끝나거나, 쓰던 사람이 쓰러지거나 붙잡히면 화면을 닫고 시점을 돌려줍니다
	const ADimhallowCharacter* User = UsingCharacter.Get();
	if (!User || !User->CanPlay() || User->IsBeingExecuted() || IsLocked()) EndLocalUse();
}

void ACommissionTerminal::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (FullScreen) EndLocalUse();
	Super::EndPlay(EndPlayReason);
}
