#include "Interaction/ChurchAltarActor.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "Interaction/ExitGateActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/RelicItem.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AChurchAltarActor::AChurchAltarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// 죽은 사람이 교회에서 멀리 있는 동료를 관전하고 있어도 남은 시간을 볼 수 있게 합니다
	bAlwaysRelevant = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	HitBox->SetupAttachment(RootComponent);
	HitBox->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
	HitBox->SetBoxExtent(FVector(60.0f, 126.0f, 60.0f));
	// 상호작용 선(Visibility)만 막습니다. 몸은 제단 자체 충돌에 막힙니다
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	RelicMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RelicMesh"));
	RelicMesh->SetupAttachment(RootComponent);
	RelicMesh->SetRelativeLocation(FVector(22.0f, 0.0f, 129.0f));
	RelicMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RelicMesh->SetReceivesDecals(false);
	RelicMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Relic(TEXT("/Game/Items/Meshes/Relic/SM_Item_Relic.SM_Item_Relic"));
	if (Relic.Succeeded()) RelicMesh->SetStaticMesh(Relic.Object);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(45.0f, 0.0f, 195.0f));
	Glow->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
	Glow->SetAttenuationRadius(900.0f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.0f);
	Glow->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Place(TEXT("/Game/Audio/Module/Altar_UrnPlace.Altar_UrnPlace"));
	if (Place.Succeeded()) PlaceSound = Place.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Beat(TEXT("/Game/Audio/Module/Altar_Bell.Altar_Bell"));
	if (Beat.Succeeded()) BeatSound = Beat.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Return(TEXT("/Game/Audio/Module/Altar_Return.Altar_Return"));
	if (Return.Succeeded()) ReturnSound = Return.Object;
}

void AChurchAltarActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AChurchAltarActor, State);
	DOREPLIFETIME(AChurchAltarActor, Returning);
	DOREPLIFETIME(AChurchAltarActor, ReturningName);
	DOREPLIFETIME(AChurchAltarActor, ReturnAt);
}

double AChurchAltarActor::ServerNow() const
{
	// 탈출 리프트가 출발한 순간부터 부활 시간이 멈춥니다
	if (const double Departed = AExitGateActor::GetDepartTime(GetWorld()); Departed >= 0.0) return Departed;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float AChurchAltarActor::GetRemaining() const
{
	return State == EAltarState::Reviving ? FMath::Max(static_cast<float>(ReturnAt - ServerNow()), 0.0f) : 0.0f;
}

FText AChurchAltarActor::GetInteractionText_Implementation() const
{
	return State == EAltarState::Idle ? NSLOCTEXT("Altar", "PlaceRelic", "유골함 올려놓기") : FText::GetEmpty();
}

FText AChurchAltarActor::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	if (State == EAltarState::Spent) return NSLOCTEXT("Altar", "Spent", "제단은 더 이상 응답하지 않습니다");
	if (State == EAltarState::Reviving)
		return FText::Format(NSLOCTEXT("Altar", "Returning", "{0} 부활까지 {1}초"), FText::FromString(ReturningName), FText::AsNumber(FMath::CeilToInt(GetRemaining())));
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	const ARelicItem* Relic = Inventory ? Cast<ARelicItem>(Inventory->GetEquippedItem()) : nullptr;
	if (!Relic) return NSLOCTEXT("Altar", "NeedRelic", "죽은 동료의 유골함을 손에 들고 올려놓으세요");
	if (!Relic->CanRevive()) return NSLOCTEXT("Altar", "NoOwner", "돌아올 사람이 없는 유골함입니다");
	bOutActionable = true;
	return FText::Format(NSLOCTEXT("Altar", "PlaceRelicOf", "{0} 올려놓기"), Relic->GetDisplayName());
}

bool AChurchAltarActor::PlaceRelicOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || State != EAltarState::Idle || !IsValid(Character) || !Character->CanPlay()) return false;
	UInventoryComponent* Inventory = Character->GetInventory();
	ARelicItem* Relic = Inventory ? Cast<ARelicItem>(Inventory->GetEquippedItem()) : nullptr;
	if (!Relic || !Relic->CanRevive()) return false;
	Returning = Relic->GetDeceased();
	ReturningName = Relic->GetDeceasedName();
	if (!Inventory->RemoveItem(Relic))
	{
		Returning = nullptr;
		return false;
	}
	// 손에 든 유골함은 사라지고, 제단이 같은 유골함을 보여 줍니다
	Relic->Destroy();
	ReturnAt = ServerNow() + ReviveTime;
	State = EAltarState::Reviving;
	OnRep_State();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Altar][Server] %s placed the keepsake of %s"), *Character->GetName(), *GetNameSafe(Returning));
	return true;
}

void AChurchAltarActor::FinishOnServer()
{
	const FVector Spot = GetActorTransform().TransformPosition(ReturnSpot);
	FVector Floor = Spot;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Spot + FVector(0, 0, 120), Spot - FVector(0, 0, 250), FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(AltarReturn), false, this)))
		Floor = Hit.ImpactPoint;
	// 제단을 등지고 신자석 쪽을 보고 섭니다
	const bool bBack = IsValid(Returning) && Returning->ReturnFromDeathOnServer(Floor, GetActorRotation().Yaw);
	// 그 사이에 나가 버렸으면 제단은 다른 유골함을 기다립니다
	State = bBack ? EAltarState::Spent : EAltarState::Idle;
	UE_LOG(LogDimhallow, Log, TEXT("[Altar][Server] %s %s"), *ReturningName, bBack ? TEXT("came back") : TEXT("could not come back"));
	Returning = nullptr;
	OnRep_State();
	ForceNetUpdate();
}

void AChurchAltarActor::PlayAt(USoundBase* Sound, float Volume, float Pitch) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation() + FVector(0, 0, 140), FRotator::ZeroRotator, Volume, Pitch, 0.0f, Attenuation);
}

void AChurchAltarActor::OnRep_State()
{
	RelicMesh->SetVisibility(State == EAltarState::Reviving);
	if (State == EAltarState::Reviving)
	{
		PlayAt(PlaceSound, 1.0f, 1.0f);
		bReturnHeard = false;
		NextBeat = 0.8f;
	}
	else if (State == EAltarState::Spent && ShownState == EAltarState::Reviving)
	{
		if (!bReturnHeard) PlayAt(ReturnSound, 1.0f, 1.0f);
		Flash = 1.0f;
	}
	ShownState = State;
}

void AChurchAltarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 기다리는 사람이 게임을 나가면 시간을 다 채우지 않고 바로 다른 유골함을 받을 수 있게 엽니다
	if (HasAuthority() && State == EAltarState::Reviving
		&& (ServerNow() >= ReturnAt || !IsValid(Returning) || Returning->IsLeaving() || Returning->IsActorBeingDestroyed())) FinishOnServer();
	if (GetNetMode() == NM_DedicatedServer) return;

	float Light = 0.0f;
	if (State == EAltarState::Reviving)
	{
		const float Done = 1.0f - FMath::Clamp(GetRemaining() / ReviveTime, 0.0f, 1.0f);
		if ((NextBeat -= DeltaSeconds) <= 0.0f)
		{
			NextBeat = FMath::Lerp(1.5f, 0.55f, Done);
			PlayAt(BeatSound, 0.5f + Done * 0.4f, 1.0f);
		}
		// 바람이 빨려 들어오다가 깨어나는 순간에 헉 하고 숨을 쉬도록 조금 먼저 틉니다
		if (!bReturnHeard && GetRemaining() <= ReturnSoundLead)
		{
			bReturnHeard = true;
			PlayAt(ReturnSound, 1.0f, 1.0f);
		}
		// 촛불처럼 일렁이면서 점점 밝아집니다
		Light = (0.15f + 0.85f * Done * Done) * (0.85f + 0.15f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 6.0f));
	}
	if (Flash > 0.0f)
	{
		Flash = FMath::Max(Flash - DeltaSeconds / 2.5f, 0.0f);
		Light = FMath::Max(Light, Flash * Flash * 4.0f);
	}
	Glow->SetVisibility(Light > 0.0f);
	Glow->SetIntensity(GlowIntensity * Light);
}
