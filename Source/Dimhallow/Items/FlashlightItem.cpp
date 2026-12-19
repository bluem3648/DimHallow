#include "Items/FlashlightItem.h"
#include "Monster/LightSourceComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AFlashlightItem::AFlashlightItem()
{
	// 바닥에서 물리로 움직일 때의 무게(손전등)
	ItemMassKg = 1.2f;
	SpotLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("SpotLight"));
	SpotLight->SetupAttachment(ItemMesh);

	// 보이는 빛과 괴물이 인식하는 원뿔(바깥 원뿔)이 일치하도록 경계를 좁게 둡니다.
	// 새하얀 빛은 가까운 곳을 하얗게 날려 버려서, 오래된 전구처럼 따뜻한 색에 밝기를 낮추고 가장자리를 부드럽게 퍼지게 합니다.
	// 안쪽 원뿔을 좁게 둬서 가운데에 하얀 원이 뭉치지 않고 중심부터 바깥으로 서서히 어두워집니다.
	// 색을 입히지 않은 맑은 빛으로, 빛을 더한다기보다 어둠을 걷어 내 비춘 물건이 제 색 그대로 보이게 합니다.
	// 실제 빛처럼 거리 제곱으로 줄어들면 발밑이나 눈앞의 물건이 몇 미터 앞보다 몇 배 밝아져 하얗게 날아가므로,
	// 거리에 따라 거의 일정하게 비추다가 끝에서만 부드럽게 사라지게 합니다. 번들거리는 반사도 줄여 하얀 얼룩이 생기지 않게 합니다.
	SpotLight->SetUseInverseSquaredFalloff(false);
	SpotLight->LightFalloffExponent = 2.0f;
	SpotLight->SetIntensityUnits(ELightUnits::Unitless);
	SpotLight->Intensity = 14.0f;
	SpotLight->SpecularScale = 0.4f;
	SpotLight->SetUseTemperature(false);
	SpotLight->SetLightColor(FLinearColor::White);
	SpotLight->AttenuationRadius = 1800.0f;
	SpotLight->InnerConeAngle = 3.0f;
	SpotLight->OuterConeAngle = 32.0f;
	SpotLight->SetVisibility(false);

	LightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("LightSource"));

	// 켜져 있는 동안 빛 괴물이 계속 쫓아오게 합니다.
	LightSource->bIgnoreAfterAttack = false;
	bMetal = true;

	InteractionText = NSLOCTEXT("Item", "PickupFlashlight", "손전등 줍기");
	DisplayName = NSLOCTEXT("Item", "Flashlight", "손전등");

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultOn(TEXT("/Game/Audio/Interaction/Flashlight_On.Flashlight_On"));
	if (DefaultOn.Succeeded()) SwitchOnSound = DefaultOn.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultOff(TEXT("/Game/Audio/Interaction/Flashlight_On.Flashlight_On"));
	if (DefaultOff.Succeeded()) SwitchOffSound = DefaultOff.Object;
}

void AFlashlightItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFlashlightItem, bOn);
}

FText AFlashlightItem::GetSlotLabel() const
{
	return WithShockLabel(FText::Format(NSLOCTEXT("Item", "FlashlightLabel", "{0} ({1})"), GetLeveledName(),
		bOn ? NSLOCTEXT("Item", "On", "켜짐") : NSLOCTEXT("Item", "Off", "꺼짐")));
}

void AFlashlightItem::OnUpgradeChanged()
{
	if (BaseBeamRadius < 0.0f) BaseBeamRadius = SpotLight->AttenuationRadius;
	SpotLight->SetAttenuationRadius(BaseBeamRadius * ForUpgrade(UpgradeRangeScale));
}

void AFlashlightItem::BeginPlay()
{
	Super::BeginPlay();

	UpdateBeam();
}

void AFlashlightItem::StartUse()
{
	bOn = !bOn;
	UpdateBeam();
	ForceNetUpdate();
	PlayItemSound(bOn ? SwitchOnSound : SwitchOffSound);
}

void AFlashlightItem::SwitchOffOnServer()
{
	if (!HasAuthority() || !bOn) return;
	bOn = false;
	UpdateBeam();
	ForceNetUpdate();
	PlayItemSound(SwitchOffSound);
}

void AFlashlightItem::PlaceBeamAt(const FTransform& HeldMeshTransform)
{
	if (!bHasBeamRest) { BeamRestLocation = SpotLight->GetRelativeLocation(); bHasBeamRest = true; }
	SpotLight->SetWorldLocation(HeldMeshTransform.TransformPosition(BeamRestLocation));
}

void AFlashlightItem::RestoreBeam()
{
	if (bHasBeamRest) SpotLight->SetRelativeLocation(BeamRestLocation);
}

void AFlashlightItem::ApplyHeldState()
{
	Super::ApplyHeldState();

	// 다른 사람 손에 맞춰 옮겨 둔 빛 위치를 원래대로 돌립니다.
	RestoreBeam();

	UpdateBeam();
}

void AFlashlightItem::OnRep_On()
{
	UpdateBeam();
}

void AFlashlightItem::OnShockChanged()
{
	bFlickerDark = false;
	if (IsAboutToShort())
		GetWorldTimerManager().SetTimer(FlickerTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			bFlickerDark = FMath::FRand() < 0.45f;
			UpdateBeam();
		}), 0.07f, true);
	else
		GetWorldTimerManager().ClearTimer(FlickerTimer);
	UpdateBeam();
}

void AFlashlightItem::UpdateBeam()
{
	// 괴물은 라이트가 보일 때만 인식하므로 가시성만 바꾸면 됩니다.
	const bool bStowed = Holder && !bEquipped;
	SpotLight->SetVisibility(bOn && !bStowed && !IsShorted() && !bFlickerDark);
}
