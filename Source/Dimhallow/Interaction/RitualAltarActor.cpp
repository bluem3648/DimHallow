#include "Interaction/RitualAltarActor.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Inventory/InventoryComponent.h"
#include "Items/OfferingItem.h"
#include "Match/SubMission.h"
#include "Monster/AltarDiggerMonster.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Candle flames on the altar slab, relative to the actor (slab centre on the ground, front +X) */
	const FVector RitualCandleSpots[] = { FVector(-25.0f, -78.0f, 96.0f), FVector(-25.0f, 78.0f, 96.0f), FVector(-42.0f, 0.0f, 94.0f) };
}

ARitualAltarActor::ARitualAltarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	RootComponent = HitBox;
	// 판석(180×100, 윗면 80)을 덮습니다. 시선만 막고, 몸은 제단 메시가 막습니다
	HitBox->SetBoxExtent(FVector(52.0f, 92.0f, 44.0f));
	HitBox->SetCollisionProfileName(TEXT("NoCollision"));
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	OfferingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OfferingMesh"));
	OfferingMesh->SetupAttachment(HitBox);
	// 판석 위에 긴 쪽(Y)을 따라 눕힙니다. 재물 메시의 원점은 몸 가운데라, 판석 윗면(80)에서 반 높이(15)만큼 올립니다
	OfferingMesh->SetRelativeLocationAndRotation(FVector(8.0f, 0.0f, 80.0f + 15.0f - 44.0f), FRotator(0.0f, 90.0f, 0.0f));
	OfferingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OfferingMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Offering/SM_Item_Offering.SM_Item_Offering"));
	if (Mesh.Succeeded()) OfferingMesh->SetStaticMesh(Mesh.Object);

	for (int32 i = 0; i < UE_ARRAY_COUNT(RitualCandleSpots); ++i)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("CandleLight_%d"), i));
		Light->SetupAttachment(HitBox);
		// 박스 중심이 땅 위 44에 있어서 그만큼 내립니다
		Light->SetRelativeLocation(RitualCandleSpots[i] - FVector(0.0f, 0.0f, 44.0f));
		Light->SetLightColor(FLinearColor(1.0f, 0.55f, 0.25f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetAttenuationRadius(900.0f);
		Light->SetSourceRadius(2.0f);
		Light->SetCastShadows(i == 0);
		Light->SetVisibility(false);
		CandleLights.Add(Light);
	}

	CandleLure = CreateDefaultSubobject<ULightSourceComponent>(TEXT("CandleLure"));
	CandleLure->TargetLightName = TEXT("CandleLight_0");
	CandleLure->bOverrideRange = true;
	CandleLure->bIgnoreAfterAttack = false;

	ChantNoise = CreateDefaultSubobject<USoundSourceComponent>(TEXT("ChantNoise"));
	DiggerClass = AAltarDiggerMonster::StaticClass();

	static ConstructorHelpers::FObjectFinder<USoundBase> Finish(TEXT("/Game/Audio/Interaction/Ritual_FinishBell.Ritual_FinishBell"));
	if (Finish.Succeeded()) FinishSound = Finish.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Chant(TEXT("/Game/Audio/Interaction/Ritual_ChantLoop.Ritual_ChantLoop"));
	if (Chant.Succeeded()) ChantSound = Chant.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Place(TEXT("/Game/Audio/Interaction/Ritual_PlaceOffering.Ritual_PlaceOffering"));
	if (Place.Succeeded()) OfferingSound = Place.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Candle(TEXT("/Game/Audio/Interaction/Ritual_CandleIgnite.Ritual_CandleIgnite"));
	if (Candle.Succeeded()) CandleSound = Candle.Object;
}

void ARitualAltarActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARitualAltarActor, bOffered);
	DOREPLIFETIME(ARitualAltarActor, bDone);
	DOREPLIFETIME(ARitualAltarActor, bChanting);
	DOREPLIFETIME(ARitualAltarActor, Progress);
}

FText ARitualAltarActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Interaction", "RitualAltar", "제단");
}

FText ARitualAltarActor::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	if (bDone) return NSLOCTEXT("Interaction", "RitualDone", "의식이 끝났습니다");
	const int32 Percent = FMath::FloorToInt(Progress * 100.0f);
	if (bOffered)
	{
		if (Character && Chanters.Contains(Character))
			return FText::Format(NSLOCTEXT("Interaction", "RitualChanting", "의식 치르는 중 {0}%"), FText::AsNumber(Percent));
		bOutActionable = true;
		return FText::Format(NSLOCTEXT("Interaction", "RitualPerform", "의식 치르기 {0}%"), FText::AsNumber(Percent));
	}
	const UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (Inventory && Cast<AOfferingItem>(Inventory->GetEquippedItem()))
	{
		bOutActionable = true;
		return NSLOCTEXT("Interaction", "RitualPlaceOffering", "재물 올리기");
	}
	return NSLOCTEXT("Interaction", "RitualNeedsOffering", "재물을 올려야 합니다");
}

bool ARitualAltarActor::HandleInteractionRequest(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || !Character->CanPlay()) return false;
	// 클라이언트가 보낸 대상만 믿지 않고, 서버에서 그 위치에서 제단을 실제로 보고 있는지 다시 봅니다
	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetViewRotation().Vector() * Character->GetInteractionDistance();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RitualAltarAim), false, Character);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || Hit.GetActor() != this) return false;
	return PlaceOffering(Character);
}

bool ARitualAltarActor::PlaceOffering(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || bOffered || bDone || !IsValid(Character) || !Character->CanPlay()) return false;
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	AOfferingItem* Offering = Inventory ? Cast<AOfferingItem>(Inventory->GetEquippedItem()) : nullptr;
	if (!Offering || !Inventory->RemoveItem(Offering)) return false;
	// 손에서 제단 위로 바로 옮겨 놓습니다. 들고 있던 재물은 없어지고 제단 위의 재물이 보입니다
	Offering->Destroy();
	bOffered = true;
	OnRep_State();
	ForceNetUpdate();
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetActorLocation(), 1200.0f, this);
	UE_LOG(LogDimhallow, Log, TEXT("[Ritual][Server] Offering laid on %s by %s"), *GetName(), *Character->GetName());
	return true;
}

bool ARitualAltarActor::StartChantOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsReadyForRitual() || !IsValid(Character) || !Character->CanPlay()) return false;
	if (FVector::Dist2D(Character->GetActorLocation(), GetActorLocation()) > ChantReach) return false;
	Chanters.AddUnique(Character);
	RefreshChanting();
	return true;
}

void ARitualAltarActor::StopChantOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !Chanters.Remove(Character)) return;
	RefreshChanting();
}

void ARitualAltarActor::DebugPlaceOffering()
{
	if (!HasAuthority() || bOffered) return;
	bOffered = true;
	OnRep_State();
}

void ARitualAltarActor::DebugAdvance(float Seconds)
{
	if (!HasAuthority() || !IsReadyForRitual()) return;
	Progress = FMath::Min(1.0f, Progress + Seconds / RitualSeconds);
	if (Progress >= 1.0f) Finish();
}

void ARitualAltarActor::RefreshChanting()
{
	const bool bNow = Chanters.Num() > 0 && IsReadyForRitual();
	if (bNow == bChanting) return;
	bChanting = bNow;
	OnRep_State();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Ritual][Server] %s chanting: %d (%.0f%%)"), *GetName(), bChanting ? 1 : 0, Progress * 100.0f);
}

void ARitualAltarActor::Finish()
{
	if (bDone) return;
	bDone = true;
	Chanters.Reset();
	bChanting = false;
	OnRep_State();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Ritual][Server] Ritual finished at %s"), *GetName());
	USubMission::Notify(GetWorld(), SubMissionEvents::RitualDone, this, 1);
}

void ARitualAltarActor::TickDiggers(float DeltaSeconds)
{
	if (!DiggerClass) return;
	if (DiggerCountdown < 0.0f) DiggerCountdown = FirstDiggerDelay;
	// 자리가 다 찼으면 시간도 멈춥니다. 하나를 잡아도 바로 다음이 나오지 않아 숨 돌릴 틈이 생깁니다
	if (CountDiggers() >= MaxDiggers) return;
	DiggerCountdown = FMath::Max(0.0f, DiggerCountdown - DeltaSeconds);
	if (DiggerCountdown > 0.0f) return;
	DiggerCountdown = DiggerInterval;
	FVector Ground;
	if (!FindDiggerSpot(Ground)) return;
	const float HalfHeight = DiggerClass->GetDefaultObject<AAltarDiggerMonster>()->GetSimpleCollisionHalfHeight();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Facing(0.0f, (GetActorLocation() - Ground).Rotation().Yaw, 0.0f);
	AAltarDiggerMonster* Digger = GetWorld()->SpawnActor<AAltarDiggerMonster>(DiggerClass, Ground + FVector(0.0f, 0.0f, HalfHeight), Facing, Params);
	if (!Digger) return;
	Diggers.Add(Digger);
	Digger->Emerge();
}

int32 ARitualAltarActor::CountDiggers()
{
	Diggers.RemoveAll([](const TWeakObjectPtr<AAltarDiggerMonster>& Digger) { return !Digger.IsValid() || Digger->IsDead(); });
	return Diggers.Num();
}

bool ARitualAltarActor::FindDiggerSpot(FVector& OutGround) const
{
	// 박스 중심이 땅 위 44에 있습니다
	const FVector Foot = GetActorLocation() - FVector(0.0f, 0.0f, 44.0f);
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const bool bHasNav = Nav && Nav->GetDefaultNavDataInstance();
	for (int32 Try = 0; Try < 16; ++Try)
	{
		const float Distance = FMath::FRandRange(DiggerMinDistance, FMath::Max(DiggerMinDistance, DiggerMaxDistance));
		FVector Spot = Foot + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * Distance;
		// 걸어 다닐 수 있는 곳에서만 나와야 돌이나 나무 속에 갇히지 않습니다
		FNavLocation OnNav;
		if (bHasNav && !Nav->ProjectPointToNavigation(Spot, OnNav, FVector(60.0f, 60.0f, 150.0f))) continue;
		if (bHasNav) Spot = OnNav.Location;
		// 길 데이터는 실제 바닥에서 조금 떠 있으므로 바닥을 다시 찾습니다
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Spot + FVector(0.0f, 0.0f, 60.0f), Spot - FVector(0.0f, 0.0f, 150.0f), FCollisionObjectQueryParams(ECC_WorldStatic)))
			Spot = Floor.ImpactPoint;
		// 큰 돌이나 나무뿌리 위는 길로 잡혀 있어도 땅이 아닙니다
		if (FMath::Abs(Spot.Z - Foot.Z) > DiggerMaxHeightDifference) continue;
		// 속이 빈 나무 기둥 안에도 길이 잡혀 있습니다. 거기서 나오면 갇히거나 땅 밑으로 밀려나므로, 몸이 들어갈 빈자리인지와
		// 의식을 치르는 사람에게 걸어갈 수 있는지를 함께 봅니다
		const AAltarDiggerMonster* Body = DiggerClass->GetDefaultObject<AAltarDiggerMonster>();
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Body->GetSimpleCollisionRadius(), Body->GetSimpleCollisionHalfHeight());
		if (GetWorld()->OverlapBlockingTestByChannel(Spot + FVector(0.0f, 0.0f, Shape.GetCapsuleHalfHeight() + 5.0f), FQuat::Identity, ECC_Pawn, Shape)) continue;
		if (bHasNav && Chanters.Num() > 0 && Chanters[0])
		{
			const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), OnNav.Location, Chanters[0]->GetActorLocation());
			if (!Path || !Path->IsValid() || Path->IsPartial()) continue;
		}
		bool bUnderPlayer = false;
		for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It && !bUnderPlayer; ++It)
			bUnderPlayer = FVector::Dist2D(It->GetActorLocation(), Spot) < 100.0f;
		if (bUnderPlayer) continue;
		OutGround = Spot;
		return true;
	}
	return false;
}

void ARitualAltarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && IsReadyForRitual() && Chanters.Num() > 0)
	{
		// 기절했거나 너무 멀어진 사람은 손을 뗀 것으로 봅니다
		Chanters.RemoveAll([this](const ADimhallowCharacter* C)
		{
			return !IsValid(C) || !C->CanPlay() || FVector::Dist2D(C->GetActorLocation(), GetActorLocation()) > ChantReach;
		});
		RefreshChanting();
		if (bChanting)
		{
			TickDiggers(DeltaSeconds);
			Progress = FMath::Min(1.0f, Progress + DeltaSeconds / RitualSeconds);
			if (Progress >= 1.0f) Finish();
		}
	}
	if (GetNetMode() == NM_DedicatedServer) return;

	// 촛불: 의식 중에는 흔들리며 타고, 끝나면 확 타올랐다가 꺼집니다
	const float Time = GetWorld()->GetTimeSeconds();
	float Scale = 0.0f;
	if (bChanting) Scale = 1.0f;
	else if (FinishedTime >= 0.0 && FlareTime > 0.0f)
	{
		const float Since = float(Time - FinishedTime);
		Scale = Since < FlareTime ? 3.0f * FMath::Square(1.0f - Since / FlareTime) : 0.0f;
	}
	for (int32 i = 0; i < CandleLights.Num(); ++i)
	{
		UPointLightComponent* Light = CandleLights[i];
		if (!Light) continue;
		const float Flicker = 0.8f + 0.12f * FMath::Sin(Time * 13.0f + i * 2.1f) + 0.08f * FMath::Sin(Time * 29.0f + i * 0.7f);
		Light->SetIntensity(CandleIntensity * Scale * Flicker);
		Light->SetVisibility(Scale > 0.0f);
	}
}

void ARitualAltarActor::PlayAltarSound(USoundBase* Sound, float Radius) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), 1.0f, 1.0f, 0.0f, Attenuation);
}

void ARitualAltarActor::OnRep_State()
{
	OfferingMesh->SetVisibility(bOffered);
	CandleLure->ManualRadius = CandleLureRadius;
	CandleLure->bEnabled = bChanting;
	ChantNoise->Radius = ChantNoiseRadius;
	if (HasAuthority()) ChantNoise->SetPlaying(bChanting);
	if (bDone && FinishedTime < 0.0)
	{
		FinishedTime = GetWorld()->GetTimeSeconds();
		PlayAltarSound(FinishSound, EffectSoundRadius * 2.0f);
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bOffered && !bShownOffering) PlayAltarSound(OfferingSound, EffectSoundRadius);
	if (bChanting && !bShownChanting) PlayAltarSound(CandleSound, EffectSoundRadius);
	bShownOffering = bOffered;
	bShownChanting = bChanting;
	if (bChanting && ChantSound && !ChantAudio)
	{
		ChantAudio = UGameplayStatics::SpawnSoundAttached(ChantSound, HitBox, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true);
		if (ChantAudio)
		{
			ChantAudio->bOverrideAttenuation = true;
			ChantAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(ChantNoiseRadius);
		}
	}
	if (!bChanting && ChantAudio)
	{
		ChantAudio->FadeOut(0.5f, 0.0f);
		ChantAudio = nullptr;
	}
}
