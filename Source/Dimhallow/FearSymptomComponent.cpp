#include "FearSymptomComponent.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Monster/MonsterBase.h"
#include "Monster/LightSeekerMonster.h"
#include "Monster/LightFearMonster.h"
#include "Monster/SoundSeekerMonster.h"
#include "Monster/ShotFearMonster.h"
#include "Monster/KidnapperMonster.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UFearSymptomComponent::UFearSymptomComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	HallucinationMonsters = { ALightSeekerMonster::StaticClass(), ALightFearMonster::StaticClass(), ASoundSeekerMonster::StaticClass(),
		AShotFearMonster::StaticClass(), AKidnapperMonster::StaticClass() };

	// 괴물 발소리를 그대로 씁니다
	for (int32 Index = 1; Index <= 10; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/Common/MonsterStep_%02d.MonsterStep_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
		if (Step.Succeeded()) PhantomStepSounds.Add(Step.Object);
	}
	// 남자 비명 4개 (freesound CC0, SourceArt/Audio/CREDITS.md)
	for (int32 Index = 1; Index <= 4; ++Index)
		ScreamSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/Player/Player_Scream_%02d.Player_Scream_%02d"), Index, Index))));
}

void UFearSymptomComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Actor = Glimpse.Get()) Actor->Destroy();
	StopTeammateFlicker();
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(PhantomStepTimer);
	Super::EndPlay(EndPlayReason);
}

bool UFearSymptomComponent::Start(EFearSymptom Symptom)
{
	if (!GetOwner()->HasAuthority()) return false;
	switch (Symptom)
	{
	case EFearSymptom::Scream:
	{
		// 모두가 같은 비명을 듣도록 서버가 고릅니다
		MulticastScream(ScreamSounds.Num() > 0 ? FMath::RandRange(0, ScreamSounds.Num() - 1) : INDEX_NONE);
		// 실제로 지르는 소리라 괴물이 듣고, 근처 사슴은 놀라 도망갑니다
		if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
			Sounds->ReportSound(GetOwner()->GetActorLocation(), ScreamNoiseRadius, GetOwner(), EMonsterSoundKind::Voice);
		AShotFearMonster::ScareByShout(GetWorld(), GetOwner());
		return true;
	}
	case EFearSymptom::Hallucination:
	case EFearSymptom::WrongWay:
	case EFearSymptom::TeammateAsMonster:
		ClientStart(Symptom);
		return true;
	default:
		return false;
	}
}

void UFearSymptomComponent::ClientStart_Implementation(EFearSymptom Symptom)
{
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	if (!Player || !Player->CanPlay()) return;
	switch (Symptom)
	{
	case EFearSymptom::Hallucination: StartHallucination(); break;
	case EFearSymptom::WrongWay: StartWrongWay(); break;
	case EFearSymptom::TeammateAsMonster: StartTeammateFlicker(); break;
	default: break;
	}
}

void UFearSymptomComponent::MulticastScream_Implementation(int32 Index)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const APawn* Pawn = GetOwner<APawn>();
	if (!bScreamHeardBySelf && Pawn && Pawn->IsLocallyControlled()) return;
	USoundBase* Sound = ScreamSounds.IsValidIndex(Index) ? ScreamSounds[Index].LoadSynchronous() : nullptr;
	if (!Sound)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Fear] No scream sound %d"), Index);
		return;
	}
	UAudioComponent* Audio = UGameplayStatics::SpawnSoundAttached(Sound, GetOwner()->GetRootComponent(), NAME_None, FVector(0.0f, 0.0f, 60.0f),
		EAttachLocation::KeepRelativeOffset, true, ScreamVolume, 1.0f, 0.0f, MakeAttenuation(ScreamHearRadius));
	UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s screams %s%s"), *GetNameSafe(GetOwner()), *Sound->GetName(), Audio ? TEXT("") : TEXT(" (out of earshot)"));
}

USoundAttenuation* UFearSymptomComponent::MakeAttenuation(float Radius)
{
	const int32 Key = FMath::RoundToInt(Radius);
	if (const TObjectPtr<USoundAttenuation>* Found = Attenuations.Find(Key)) return *Found;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
	Attenuations.Add(Key, Attenuation);
	return Attenuation;
}

bool UFearSymptomComponent::GetView(FVector& OutEye, FVector& OutForward) const
{
	const APawn* Pawn = GetOwner<APawn>();
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC) return false;
	FRotator Rotation;
	PC->GetPlayerViewPoint(OutEye, Rotation);
	OutForward = Rotation.Vector();
	return true;
}

TSubclassOf<AMonsterBase> UFearSymptomComponent::PickMonster() const
{
	TArray<TSubclassOf<AMonsterBase>> Valid;
	for (const TSubclassOf<AMonsterBase>& Class : HallucinationMonsters) if (Class) Valid.Add(Class);
	return Valid.Num() > 0 ? Valid[FMath::RandRange(0, Valid.Num() - 1)] : nullptr;
}

AActor* UFearSymptomComponent::SpawnLookalike(TSubclassOf<AMonsterBase> Class, const FTransform& Transform, float& OutHalfHeight, bool bWithLight)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Actor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), Transform, Params);
	if (!Actor) return nullptr;
	Actor->SetReplicates(false);
	USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Root"));
	Actor->SetRootComponent(Root);
	Root->RegisterComponent();
	Root->SetWorldTransform(Transform);

	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(Actor, TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(true);
	Body->RegisterComponent();
	OutHalfHeight = AMonsterBase::SetupLookalike(Class, Body);
	if (OutHalfHeight < 0.0f)
	{
		Actor->Destroy();
		return nullptr;
	}

	if (bWithLight && GlimpseLightIntensity > 0.0f)
	{
		// 어둠 속에서 윤곽만 겨우 보이게 아주 약한 빛을 둡니다
		UPointLightComponent* Light = NewObject<UPointLightComponent>(Actor, TEXT("Faint"));
		Light->SetupAttachment(Root);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(GlimpseLightIntensity);
		Light->SetAttenuationRadius(GlimpseLightRadius);
		Light->SetLightColor(FLinearColor(0.6f, 0.7f, 0.85f));
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		Light->SetRelativeLocation(FVector(120.0f, 0.0f, 40.0f));
	}
	return Actor;
}

void UFearSymptomComponent::StartHallucination()
{
	if (Glimpse.IsValid() || PhantomStepsLeft > 0) return;
	if (FMath::FRand() < PhantomStepChance || !StartGlimpse()) StartPhantomSteps();
}

bool UFearSymptomComponent::StartGlimpse()
{
	FVector Eye, Forward;
	if (!GetView(Eye, Forward)) return false;
	const TSubclassOf<AMonsterBase> Class = PickMonster();
	if (!Class) return false;
	const FVector Flat = FVector(Forward.X, Forward.Y, 0.0f).GetSafeNormal();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FearGlimpse), false, GetOwner());

	// 시야 가장자리에서 서 있을 수 있고 눈에서 보이는 곳을 몇 번 찾아봅니다
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const float Angle = FMath::FRandRange(GlimpseMinAngle, GlimpseMaxAngle) * (FMath::RandBool() ? 1.0f : -1.0f);
		const FVector Direction = Flat.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector Guess = GetOwner()->GetActorLocation() + Direction * FMath::FRandRange(GlimpseMinDistance, GlimpseMaxDistance);
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, Guess + FVector(0, 0, 600), Guess - FVector(0, 0, 2000), ECC_Visibility, Params)) continue;
		if (Ground.ImpactNormal.Z < 0.7f) continue;

		const FRotator Facing(0.0f, (GetOwner()->GetActorLocation() - Ground.ImpactPoint).Rotation().Yaw, 0.0f);
		float HalfHeight = 0.0f;
		AActor* Actor = SpawnLookalike(Class, FTransform(Facing, Ground.ImpactPoint), HalfHeight, true);
		if (!Actor) return false;
		Actor->SetActorLocation(Ground.ImpactPoint + FVector(0, 0, HalfHeight));
		// 가슴께가 눈에서 보여야 합니다
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(FearGlimpseSight), false, GetOwner());
		Sight.AddIgnoredActor(Actor);
		if (GetWorld()->LineTraceTestByChannel(Eye, Ground.ImpactPoint + FVector(0, 0, HalfHeight * 1.2f), ECC_Visibility, Sight))
		{
			Actor->Destroy();
			continue;
		}
		Glimpse = Actor;
		GlimpseAge = GlimpseLookedAt = 0.0f;
		UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s glimpses a %s %.0f cm away"), *GetNameSafe(GetOwner()), *Class->GetName(), FVector::Dist(Eye, Ground.ImpactPoint));
		return true;
	}
	return false;
}

void UFearSymptomComponent::StartPhantomSteps()
{
	if (PhantomStepSounds.Num() == 0) return;
	FVector Eye, Forward;
	if (!GetView(Eye, Forward)) return;
	// 등 뒤 조금 옆에서 다가옵니다
	const FVector Back = -FVector(Forward.X, Forward.Y, 0.0f).GetSafeNormal().RotateAngleAxis(FMath::FRandRange(-40.0f, 40.0f), FVector::UpVector);
	const FVector Feet = GetOwner()->GetActorLocation() - FVector(0, 0, 80.0f);
	PhantomStepFrom = Feet + Back * PhantomStepStartDistance;
	PhantomStepTo = Feet + Back * PhantomStepEndDistance;
	PhantomStepsTotal = PhantomStepsLeft = FMath::RandRange(PhantomStepsMin, FMath::Max(PhantomStepsMin, PhantomStepsMax));
	GetWorld()->GetTimerManager().SetTimer(PhantomStepTimer, this, &UFearSymptomComponent::PlayPhantomStep, PhantomStepInterval, true, 0.0f);
	UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s hears %d steps behind"), *GetNameSafe(GetOwner()), PhantomStepsTotal);
}

void UFearSymptomComponent::PlayPhantomStep()
{
	if (PhantomStepsLeft <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(PhantomStepTimer);
		return;
	}
	const int32 Done = PhantomStepsTotal - PhantomStepsLeft;
	const float Alpha = PhantomStepsTotal > 1 ? float(Done) / (PhantomStepsTotal - 1) : 1.0f;
	const FVector At = FMath::Lerp(PhantomStepFrom, PhantomStepTo, Alpha);
	USoundBase* Step = PhantomStepSounds[FMath::RandRange(0, PhantomStepSounds.Num() - 1)];
	UGameplayStatics::PlaySoundAtLocation(this, Step, At, PhantomStepVolume * FMath::FRandRange(0.85f, 1.0f), FMath::FRandRange(0.92f, 1.05f), 0.0f, MakeAttenuation(2000.0f));
	--PhantomStepsLeft;
}

void UFearSymptomComponent::StartWrongWay()
{
	if (WrongWayLeft > 0.0f) return;
	FVector Eye, Forward;
	if (!GetView(Eye, Forward)) return;
	// 옆이나 뒤쪽으로, 마음대로 몇 걸음 걸어갑니다
	const float Side = FMath::RandBool() ? 1.0f : -1.0f;
	WrongWayDirection = FVector(Forward.X, Forward.Y, 0.0f).GetSafeNormal().RotateAngleAxis(Side * FMath::FRandRange(60.0f, 150.0f), FVector::UpVector);
	WrongWayTotal = WrongWayLeft = FMath::FRandRange(WrongWayMinTime, FMath::Max(WrongWayMinTime, WrongWayMaxTime));
	WrongWayTurnRate = Side * FMath::FRandRange(0.5f, 1.0f) * WrongWayTurn / WrongWayTotal;
	UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s walks off the wrong way for %.1f s"), *GetNameSafe(GetOwner()), WrongWayTotal);
}

void UFearSymptomComponent::StartTeammateFlicker()
{
	if (FlickerLeft > 0.0f) return;
	FVector Eye, Forward;
	if (!GetView(Eye, Forward)) { StartHallucination(); return; }
	APawn* Best = nullptr;
	float BestDistance = TeammateMaxDistance;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Other = *It;
		if (Other == GetOwner() || !Other->CanPlay()) continue;
		const FVector To = Other->GetActorLocation() - Eye;
		const float Distance = To.Size();
		if (Distance > BestDistance || FVector::DotProduct(Forward, To / FMath::Max(Distance, 1.0f)) < FMath::Cos(FMath::DegreesToRadians(TeammateViewAngle))) continue;
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(FearFlicker), false, GetOwner());
		Sight.AddIgnoredActor(Other);
		if (GetWorld()->LineTraceTestByChannel(Eye, Other->GetActorLocation(), ECC_Visibility, Sight)) continue;
		Best = Other;
		BestDistance = Distance;
	}
	// 보이는 동료가 없으면 대신 환각을 봅니다
	if (!Best) { StartHallucination(); return; }

	float HalfHeight = 0.0f;
	AActor* Monster = SpawnLookalike(PickMonster(), Best->GetActorTransform(), HalfHeight, false);
	if (!Monster) return;
	// 동료의 캡슐 바닥에 괴물 발을 맞춰 붙입니다
	Monster->AttachToActor(Best, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	const float TeammateHalf = Best->GetRootComponent()->Bounds.BoxExtent.Z;
	Monster->SetActorRelativeLocation(FVector(0.0f, 0.0f, HalfHeight - TeammateHalf));
	Monster->SetActorHiddenInGame(true);
	FlickerTeammate = Best;
	FlickerMonster = Monster;
	FlickerLeft = FlickerTime;
	FlickerPhaseLeft = 0.0f;
	bFlickerShowingMonster = false;
	UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s sees %s flicker into a monster"), *GetNameSafe(GetOwner()), *Best->GetName());
}

void UFearSymptomComponent::SetTeammateAsMonster(bool bMonster)
{
	ACharacter* Teammate = Cast<ACharacter>(FlickerTeammate.Get());
	AActor* Monster = FlickerMonster.Get();
	if (!Teammate || !Monster) return;
	bFlickerShowingMonster = bMonster;
	Monster->SetActorHiddenInGame(!bMonster);
	if (bMonster)
	{
		// 몸과 든 물건을 숨깁니다. 손전등 빛은 그대로 둡니다
		FlickerHiddenParts.Reset();
		TArray<USceneComponent*> Parts;
		Teammate->GetMesh()->GetChildrenComponents(true, Parts);
		Parts.Add(Teammate->GetMesh());
		for (USceneComponent* Part : Parts)
		{
			if (!Part || Part->IsA<ULightComponent>()) continue;
			FlickerHiddenParts.Emplace(Part, Part->IsVisible());
			Part->SetVisibility(false, false);
		}
	}
	else
	{
		for (const TPair<TWeakObjectPtr<USceneComponent>, bool>& Part : FlickerHiddenParts)
			if (USceneComponent* Component = Part.Key.Get()) Component->SetVisibility(Part.Value, false);
		FlickerHiddenParts.Reset();
	}
}

void UFearSymptomComponent::StopTeammateFlicker()
{
	if (bFlickerShowingMonster) SetTeammateAsMonster(false);
	if (AActor* Monster = FlickerMonster.Get()) Monster->Destroy();
	FlickerMonster.Reset();
	FlickerTeammate.Reset();
	FlickerLeft = 0.0f;
}

void UFearSymptomComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APawn* Pawn = GetOwner<APawn>();
	if (!Pawn || !Pawn->IsLocallyControlled()) return;
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Pawn);
	const bool bCanPlay = Player && Player->CanPlay();

	// 몸이 제멋대로 걸어갑니다. 처음과 끝은 부드럽게 붙었다 풀립니다
	if (WrongWayLeft > 0.0f)
	{
		WrongWayLeft -= DeltaTime;
		if (bCanPlay && Player->CanMoveInCurrentState())
		{
			const float Alpha = 1.0f - FMath::Max(WrongWayLeft, 0.0f) / WrongWayTotal;
			const float Pull = FMath::Sin(PI * Alpha);
			Pawn->AddMovementInput(WrongWayDirection, WrongWayStrength * Pull);
			if (AController* Controller = Pawn->GetController())
				Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.0f, WrongWayTurnRate * Pull * DeltaTime * 1.57f, 0.0f));
		}
	}

	// 똑바로 쳐다보거나, 가까이 가거나, 시간이 지나면 사라집니다
	if (AActor* Actor = Glimpse.Get())
	{
		GlimpseAge += DeltaTime;
		FVector Eye, Forward;
		bool bGone = !bCanPlay || GlimpseAge >= GlimpseMaxTime || !GetView(Eye, Forward);
		if (!bGone)
		{
			const FVector To = Actor->GetActorLocation() - Eye;
			if (To.Size() < GlimpseVanishDistance) bGone = true;
			else if (FVector::DotProduct(Forward, To.GetSafeNormal()) >= FMath::Cos(FMath::DegreesToRadians(GlimpseLookAngle)))
				bGone = (GlimpseLookedAt += DeltaTime) >= GlimpseLookTime;
		}
		if (bGone)
		{
			Actor->Destroy();
			Glimpse.Reset();
		}
	}

	// 동료가 괴물로 보였다 돌아왔다 합니다
	if (FlickerLeft > 0.0f)
	{
		FlickerLeft -= DeltaTime;
		FlickerPhaseLeft -= DeltaTime;
		if (FlickerLeft <= 0.0f || !bCanPlay || !FlickerTeammate.IsValid()) StopTeammateFlicker();
		else if (FlickerPhaseLeft <= 0.0f)
		{
			SetTeammateAsMonster(!bFlickerShowingMonster);
			FlickerPhaseLeft = bFlickerShowingMonster ? FMath::FRandRange(FlickerMonsterMin, FlickerMonsterMax) : FMath::FRandRange(FlickerNormalMin, FlickerNormalMax);
		}
	}
}
