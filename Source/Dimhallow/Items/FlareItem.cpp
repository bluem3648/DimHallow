#include "Items/FlareItem.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

AFlareItem::AFlareItem()
{
	// 바닥에서 물리로 움직일 때의 무게(조명탄)
	ItemMassKg = 0.6f;
	PointLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PointLight"));
	PointLight->SetupAttachment(ItemMesh);

	// 붉은 불꽃 색입니다. 괴물이 인식하는 범위는 감쇠 반경을 그대로 씁니다.
	PointLight->SetIntensityUnits(ELightUnits::Candelas);
	PointLight->Intensity = 2500.0f;
	PointLight->AttenuationRadius = 2500.0f;
	PointLight->SetLightColor(FLinearColor(1.0f, 0.25f, 0.15f));
	PointLight->SetVisibility(false);

	// 미끼 빛입니다. 빛 괴물은 조명탄을 보면 다른 대상을 버리고 꺼질 때까지 조명탄만 공격하고, 조명탄 빛 속의 플레이어는 보지 못합니다.
	LightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("LightSource"));
	LightSource->bDecoy = true;
	LightSource->bIgnoreAfterAttack = false;

	// 타는 동안 피어오르는 연기입니다. 불을 붙이기 전에는 꺼져 있습니다.
	Smoke = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Smoke"));
	Smoke->SetupAttachment(ItemMesh);
	Smoke->SetAutoActivate(false);
	// 조명탄이 굴러도 연기는 위로 피어오르게 회전은 따라가지 않습니다.
	Smoke->SetUsingAbsoluteRotation(true);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultSmoke(TEXT("/Game/NiagaraExamples/FX_Smoke/NS_Chimney_Smoke.NS_Chimney_Smoke"));
	if (DefaultSmoke.Succeeded()) Smoke->SetAsset(DefaultSmoke.Object);

	// 타는 조명탄에서 튀는 불티입니다.
	Sparks = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(ItemMesh);
	Sparks->SetAutoActivate(false);
	Sparks->SetUsingAbsoluteRotation(true);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultSparks(TEXT("/Game/NiagaraExamples/FX_Sparks/NS_Spark_Continuous.NS_Spark_Continuous"));
	if (DefaultSparks.Succeeded()) Sparks->SetAsset(DefaultSparks.Object);

	InteractionText = NSLOCTEXT("Item", "PickupFlare", "조명탄 줍기");
	DisplayName = NSLOCTEXT("Item", "Flare", "조명탄");

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultIgnite(TEXT("/Game/Audio/Items/SW_FlareIgnite.SW_FlareIgnite"));
	if (DefaultIgnite.Succeeded()) IgniteSound = DefaultIgnite.Object;
	// the ignition's own hiss, cut into a loop, keeps going while it burns
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultBurn(TEXT("/Game/Audio/Items/Flare_BurnLoop.Flare_BurnLoop"));
	if (DefaultBurn.Succeeded()) BurnSound = DefaultBurn.Object;
}

void AFlareItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFlareItem, bLit);
}

void AFlareItem::StartUse()
{
	if (bLit) return;
	UInventoryComponent* Inventory = Holder->FindComponentByClass<UInventoryComponent>();
	if (!Inventory) return;

	// 클라이언트가 보낸 방향을 쓰지 않고 서버가 아는 소유자의 시점과 조준 방향으로 던집니다.
	APawn* Thrower = Holder;
	const FVector EyeLocation = Thrower->GetPawnViewLocation();
	FRotator Aim = Thrower->GetBaseAimRotation().GetNormalized();
	Aim.Pitch = FMath::Min(Aim.Pitch + ThrowUpAngle, 89.0f);
	const FVector Direction = Aim.Vector();

	// 벽에 붙어서 던지면 벽 너머에서 나오지 않도록 놓는 지점을 벽 앞으로 당깁니다.
	FVector Start = EyeLocation + Direction * ThrowStartDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ThrowFlare), false, Thrower);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, EyeLocation, Start, ECC_Visibility, Params))
	{
		Start = Hit.Location - Direction * 10.0f;
	}

	// 슬롯을 비운 뒤 일반 아이템처럼 월드에 꺼내고, 불을 붙여 던집니다.
	Inventory->RemoveItem(this);
	OnDropped(Start);
	SetActorRotation(Aim);
	bLit = true;
	ApplyLitState();
	PlayItemSound(IgniteSound);

	// 물리 몸체가 있어야 날아갑니다. 블루프린트에서 단순 충돌이 있는 메시를 지정해야 합니다.
	if (ItemMesh->GetStaticMesh() && ItemMesh->GetBodySetup())
	{
		// 탱탱볼처럼 튀지 않게, 바닥에 닿으면 거의 튀지 않고 금방 멈추게 합니다.
		UPhysicalMaterial* Surface = NewObject<UPhysicalMaterial>(this);
		Surface->Restitution = BounceRestitution;
		Surface->Friction = GroundFriction;
		Surface->bOverrideRestitutionCombineMode = true;
		Surface->RestitutionCombineMode = EFrictionCombineMode::Min;
		ItemMesh->SetPhysMaterialOverride(Surface);
		ItemMesh->SetAngularDamping(RollDamping);
		ItemMesh->SetSimulatePhysics(true);
		ItemMesh->SetPhysicsLinearVelocity(Direction * ThrowSpeed + Thrower->GetVelocity());
	}
	else
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Flare][Server] %s has no mesh collision; it stays where it was released"), *GetName());
	}

	GetWorldTimerManager().SetTimer(BurnOutTimer, this, &AFlareItem::BurnOut, GetBurnDuration(), false);
	ForceNetUpdate();

	UE_LOG(LogDimhallow, Log, TEXT("[Flare][Server] %s threw %s / burns for %.1f s"),
		*GetNameSafe(Thrower), *GetName(), GetBurnDuration());
}

void AFlareItem::OnUpgradeChanged()
{
	if (BaseLightRadius < 0.0f) BaseLightRadius = PointLight->AttenuationRadius;
	PointLight->SetAttenuationRadius(BaseLightRadius * ForUpgrade(UpgradeRangeScale));
}

void AFlareItem::OnRep_Lit()
{
	ApplyLitState();
}

void AFlareItem::ApplyLitState()
{
	// 괴물은 라이트가 보일 때만 인식하므로 가시성만 바꾸면 됩니다.
	PointLight->SetVisibility(bLit);
	if (bLit && Smoke->GetAsset() && !Smoke->IsActive()) Smoke->Activate(true);
	if (bLit && Sparks->GetAsset() && !Sparks->IsActive()) Sparks->Activate(true);
	if (!bLit) return;

	// the hiss keeps going after the strike for as long as it burns; it goes with the flare when it burns out
	if (BurnSound && !BurnAudio && GetNetMode() != NM_DedicatedServer)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
		BurnAudio = UGameplayStatics::SpawnSoundAttached(BurnSound, ItemMesh, NAME_None, FVector::ZeroVector,
			EAttachLocation::SnapToTarget, true, BurnSoundVolume, 1.f, 0.f, Attenuation, nullptr, false);
		if (BurnAudio) BurnAudio->FadeIn(1.5f, BurnSoundVolume);
	}

	// 던진 조명탄은 바닥과 벽에만 부딪힙니다. Visibility를 무시해서 줍기 대상에서 빠지고 빛도 가리지 않습니다.
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ItemMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	ItemMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
}

void AFlareItem::BurnOut()
{
	UE_LOG(LogDimhallow, Log, TEXT("[Flare][Server] %s burnt out"), *GetName());
	Destroy();
}
