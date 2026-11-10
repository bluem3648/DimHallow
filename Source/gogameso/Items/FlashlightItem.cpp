#include "Items/FlashlightItem.h"
#include "Monster/LightSourceComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AFlashlightItem::AFlashlightItem()
{
	SpotLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("SpotLight"));
	SpotLight->SetupAttachment(ItemMesh);

	// 보이는 빛과 괴물이 인식하는 원뿔(바깥 원뿔)이 일치하도록 경계를 좁게 둡니다.
	// 새하얀 빛은 가까운 곳을 하얗게 날려 버려서, 오래된 전구처럼 따뜻한 색에 밝기를 낮추고 가장자리를 부드럽게 퍼지게 합니다.
	// 안쪽 원뿔을 좁게 둬서 가운데에 하얀 원이 뭉치지 않고 중심부터 바깥으로 서서히 어두워집니다.
	SpotLight->SetIntensityUnits(ELightUnits::Candelas);
	SpotLight->Intensity = 800.0f;
	SpotLight->SetUseTemperature(true);
	SpotLight->SetTemperature(3500.0f);
	SpotLight->AttenuationRadius = 1800.0f;
	SpotLight->InnerConeAngle = 3.0f;
	SpotLight->OuterConeAngle = 32.0f;
	SpotLight->SetVisibility(false);

	LightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("LightSource"));

	// 켜져 있는 동안 빛 괴물이 계속 쫓아오게 합니다.
	LightSource->bIgnoreAfterAttack = false;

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
	return FText::Format(NSLOCTEXT("Item", "FlashlightLabel", "{0} ({1})"), DisplayName,
		bOn ? NSLOCTEXT("Item", "On", "켜짐") : NSLOCTEXT("Item", "Off", "꺼짐"));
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

void AFlashlightItem::UpdateBeam()
{
	// 괴물은 라이트가 보일 때만 인식하므로 가시성만 바꾸면 됩니다.
	const bool bStowed = Holder && !bEquipped;
	SpotLight->SetVisibility(bOn && !bStowed);
}
