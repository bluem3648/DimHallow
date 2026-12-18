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
#include "Animation/AnimSequenceBase.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/GameStateBase.h"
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
	// 이상한 모션: 웃긴 춤(Meshy 프리셋)과 기괴한 동작. 춤·트월킹처럼 다리를 쓰는 건 걸을 때도 몸 전체로, 서서 하는 동작은 걸을 때 상체만
	auto AddMotion = [this](const TCHAR* Name, bool bUpperOnly)
	{
		FFearMotion& M = StrangeMotions.AddDefaulted_GetRef();
		M.Animation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Characters/Player/Anims/Fear/A_Fear_%s.A_Fear_%s"), Name, Name)));
		M.bUpperBodyWhileMoving = bUpperOnly;
	};
	AddMotion(TEXT("Twerk"), false);
	AddMotion(TEXT("Dance1"), false);
	AddMotion(TEXT("Dance2"), false);
	AddMotion(TEXT("Dance3"), false);
	AddMotion(TEXT("Breakdance"), false);
	AddMotion(TEXT("MummyStagger"), true);
	AddMotion(TEXT("Contort"), true);
	AddMotion(TEXT("HeadPain"), true);
	AddMotion(TEXT("Electrocuted"), true);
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
	case EFearSymptom::StrangeMotion:
	{
		float Total = 0.0f;
		for (const FFearMotion& M : StrangeMotions) Total += M.Weight;
		if (Total <= 0.0f) return false;
		float Roll = FMath::FRand() * Total;
		int32 Index = 0;
		for (; Index < StrangeMotions.Num() - 1; ++Index)
		{
			Roll -= StrangeMotions[Index].Weight;
			if (Roll < 0.0f) break;
		}
		StartStrangeMotion(Index);
		return true;
	}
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

void UFearSymptomComponent::StartStrangeMotion(int32 Index)
{
	if (!GetOwner()->HasAuthority() || StrangeMotions.Num() == 0) return;
	if (!StrangeMotions.IsValidIndex(Index)) Index = FMath::RandRange(0, StrangeMotions.Num() - 1);
	// 길이는 모션 길이를 기준으로 하되 너무 짧으면 반복하고 길면 자릅니다. 모두 같은 길이로 보이게 서버가 정합니다
	const UAnimSequenceBase* Anim = StrangeMotions[Index].Animation.LoadSynchronous();
	const float Length = Anim ? Anim->GetPlayLength() : StrangeMotionMinTime;
	float Duration = Length;
	if (Duration < StrangeMotionMinTime) Duration = Length * FMath::CeilToFloat(StrangeMotionMinTime / FMath::Max(Length, 0.1f));
	Duration = FMath::Min(Duration, FMath::Max(StrangeMotionMaxTime, StrangeMotionMinTime));
	Motion.Index = Index;
	Motion.Duration = Duration;
	Motion.StartTime = GetServerTime();
	++Motion.Serial;
	// 듣고 있는 서버(호스트)는 복제 알림을 받지 않으므로 직접 틉니다
	OnRep_Motion();
}

float UFearSymptomComponent::GetServerTime() const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f);
}

void UFearSymptomComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFearSymptomComponent, Motion);
}

void UFearSymptomComponent::OnRep_Motion()
{
	const int32 Index = Motion.Index;
	// 나중에 보이기 시작한 동료에게는 남은 시간만큼만 보입니다
	const float Duration = Motion.Duration - FMath::Max(0.0f, GetServerTime() - Motion.StartTime);
	if (GetNetMode() == NM_DedicatedServer || !StrangeMotions.IsValidIndex(Index) || Duration <= 0.0f) return;
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	UAnimSequenceBase* Anim = StrangeMotions[Index].Animation.LoadSynchronous();
	if (!Player || !Player->GetMesh() || !Anim)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Fear] No strange motion %d"), Index);
		return;
	}
	// 숨긴 복제 몸이 모션을 돌리고, 몸은 그 자세를 읽어 덮습니다(가면 쥐어뜯기와 같은 방식). 처음 필요할 때 만듭니다
	if (!MotionPoseMesh)
	{
		MotionPoseMesh = NewObject<USkeletalMeshComponent>(Player, TEXT("FearMotionPoseMesh"));
		// 몸의 자식이면 몸보다 늦게 계산돼 서로 기다리게 되므로 캡슐에 붙입니다. 자세만 읽고 위치는 쓰지 않습니다
		MotionPoseMesh->SetupAttachment(Player->GetCapsuleComponent());
		MotionPoseMesh->SetSkeletalMeshAsset(Player->GetMesh()->GetSkeletalMeshAsset());
		MotionPoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MotionPoseMesh->SetHiddenInGame(true);
		MotionPoseMesh->SetCastShadow(false);
		MotionPoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		MotionPoseMesh->RegisterComponent();
		Player->GetMesh()->AddTickPrerequisiteComponent(MotionPoseMesh);
	}
	MotionPoseMesh->PlayAnimation(Anim, true);
	MotionIndex = Index;
	MotionLeft = MotionTotal = Duration;
	MotionUpperOnly = 0.0f;
	UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s does %s for %.1f s"), *GetNameSafe(Player), *Anim->GetName(), Duration);
}

void UFearSymptomComponent::ApplyStrangeMotion(USkeletalMeshComponent* PoseMesh)
{
	if (MotionIndex == INDEX_NONE || !MotionPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset()) return;
	const ADimhallowCharacter* Body = Cast<ADimhallowCharacter>(GetOwner());
	if (!Body || !Body->CanPlay() || Body->IsBeingExecuted()) return;
	const TArray<FTransform>& Source = MotionPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Source.Num() != Pose.Num() || Source.Num() == 0) return;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	// 들어가고 나올 때 부드럽게 섞습니다
	const float Blend = StrangeMotionBlendTime > 0.0f
		? FMath::Min(FMath::Clamp((MotionTotal - MotionLeft) / StrangeMotionBlendTime, 0.0f, 1.0f), FMath::Clamp(MotionLeft / StrangeMotionBlendTime, 0.0f, 1.0f)) : 1.0f;
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, Blend);
	if (Alpha <= 0.0f) return;
	const int32 Upper = Skeleton.FindBoneIndex(StrangeMotionUpperRoot);
	const int32 UpperParent = Upper != INDEX_NONE ? Skeleton.GetParentIndex(Upper) : INDEX_NONE;
	// 걷는 동안 상체만 하는 모션은 상체를 골반 기준으로 옮겨 붙이고, 다리와 골반은 걷기 그대로 둡니다
	const FTransform UpperToBody = Pose.IsValidIndex(UpperParent) ? Source[UpperParent].Inverse() * Pose[UpperParent] : FTransform::Identity;
	auto IsUpper = [&](int32 Bone)
	{
		int32 Up = Bone;
		while (Up != INDEX_NONE && Up != Upper) Up = Skeleton.GetParentIndex(Up);
		return Up == Upper && Upper != INDEX_NONE;
	};
	for (int32 Bone = 1; Bone < Pose.Num(); ++Bone)
	{
		// 몸 전체: 모션 자세를 그대로. 상체만: 상체 뼈는 골반 기준으로 옮긴 자세, 하체는 둘 사이를 MotionUpperOnly만큼 걷기 쪽으로
		const FTransform Whole = Source[Bone];
		FTransform Wanted = Whole;
		if (MotionUpperOnly > 0.0f)
		{
			if (IsUpper(Bone))
			{
				const FTransform Moved = Source[Bone] * UpperToBody;
				Wanted.SetRotation(FQuat::Slerp(Whole.GetRotation(), Moved.GetRotation(), MotionUpperOnly).GetNormalized());
				Wanted.SetTranslation(FMath::Lerp(Whole.GetTranslation(), Moved.GetTranslation(), MotionUpperOnly));
			}
			else
			{
				Wanted.SetRotation(FQuat::Slerp(Whole.GetRotation(), Pose[Bone].GetRotation(), MotionUpperOnly).GetNormalized());
				Wanted.SetTranslation(FMath::Lerp(Whole.GetTranslation(), Pose[Bone].GetTranslation(), MotionUpperOnly));
			}
		}
		Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Wanted.GetRotation(), Alpha).GetNormalized());
		Pose[Bone].SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Wanted.GetTranslation(), Alpha));
	}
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

ACharacter* UFearSymptomComponent::PickGlimpseMate() const
{
	TArray<ACharacter*> Others;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
		if (*It != GetOwner() && It->GetMesh() && It->GetMesh()->GetSkeletalMeshAsset()) Others.Add(*It);
	if (Others.Num() > 0) return Others[FMath::RandRange(0, Others.Num() - 1)];
	return Cast<ACharacter>(GetOwner());
}

AActor* UFearSymptomComponent::SpawnLookalike(TSubclassOf<AMonsterBase> Class, const FTransform& Transform, float& OutHalfHeight, bool bWithLight, const ACharacter* Mate)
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
	if (Mate)
	{
		// 동료의 모습: 같은 몸과 옷, 같은 애니메이션 블루프린트(움직임이 없어 가만히 서 있음)
		const USkeletalMeshComponent* Source = Mate->GetMesh();
		OutHalfHeight = Source && Source->GetSkeletalMeshAsset() && Mate->GetCapsuleComponent() ? Mate->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : -1.0f;
		if (OutHalfHeight >= 0.0f)
		{
			Body->SetSkeletalMeshAsset(Source->GetSkeletalMeshAsset());
			for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index) Body->SetMaterial(Index, Source->GetMaterial(Index));
			Body->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -OutHalfHeight), Source->GetRelativeRotation());
			Body->SetRelativeScale3D(Source->GetRelativeScale3D());
			if (UClass* Anim = const_cast<USkeletalMeshComponent*>(Source)->GetAnimClass()) Body->SetAnimInstanceClass(Anim);
		}
	}
	else OutHalfHeight = AMonsterBase::SetupLookalike(Class, Body);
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
	// 괴물 대신 동료가 저쪽에 가만히 서 있는 환각일 때도 있습니다
	ACharacter* Mate = FMath::FRand() < PlayerGlimpseChance ? PickGlimpseMate() : nullptr;
	const TSubclassOf<AMonsterBase> Class = Mate ? nullptr : PickMonster();
	if (!Class && !Mate) return false;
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
		AActor* Actor = SpawnLookalike(Class, FTransform(Facing, Ground.ImpactPoint), HalfHeight, true, Mate);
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
		// 그 괴물의 소리도 같이 들립니다. 나를 관전하는 사람도 같은 환각을 봅니다
		if (Class) PlayLookalikeSound(Class, Actor->GetActorLocation());
		ServerShareGlimpse(Class, Mate, Actor->GetActorLocation(), Facing.Yaw);
		UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s glimpses %s %.0f cm away"), *GetNameSafe(GetOwner()), Mate ? *FString::Printf(TEXT("player look-alike of %s"), *Mate->GetName()) : *Class->GetName(), FVector::Dist(Eye, Ground.ImpactPoint));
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
	const int32 StepIndex = FMath::RandRange(0, PhantomStepSounds.Num() - 1);
	USoundBase* Step = PhantomStepSounds[StepIndex];
	ServerShareStep(At, StepIndex);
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
		// 난간·상자처럼 허리 높이에 걸리는 게 있어도 머리가 보이면 보이는 것으로 칩니다. 서로 들고 있는 물건은 막지 않습니다
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(FearFlicker), false, GetOwner());
		Sight.AddIgnoredActor(Other);
		TArray<AActor*> Attached;
		GetOwner()->GetAttachedActors(Attached, false, true);
		Other->GetAttachedActors(Attached, false, true);
		Sight.AddIgnoredActors(Attached);
		const float Half = Other->GetRootComponent()->Bounds.BoxExtent.Z;
		const FVector Points[] = { Other->GetActorLocation() + FVector(0.0f, 0.0f, Half * 0.8f), Other->GetActorLocation() };
		bool bSeen = false;
		for (const FVector& Point : Points) bSeen |= !GetWorld()->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Sight);
		if (!bSeen) continue;
		Best = Other;
		BestDistance = Distance;
	}
	// 보이는 동료가 없으면 대신 환각을 봅니다
	if (!Best)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Fear] %s has no teammate in view, sees a hallucination instead"), *GetNameSafe(GetOwner()));
		StartHallucination();
		return;
	}

	float HalfHeight = 0.0f;
	FlickerClass = PickMonster();
	bFlickerCried = false;
	AActor* Monster = SpawnLookalike(FlickerClass, Best->GetActorTransform(), HalfHeight, false);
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
	// 이상한 모션은 보는 모든 컴퓨터에서 시간을 셉니다. 쓰러지거나 죽으면 바로 풀립니다
	if (MotionIndex != INDEX_NONE && Pawn)
	{
		// 쓰러지거나 죽거나 괴물에게 잡히면 바로 멈춥니다. 섞어 빠지면 래그돌·처형 자세 위에 춤이 잠깐 겹칩니다
		const ADimhallowCharacter* Body = Cast<ADimhallowCharacter>(Pawn);
		if (Body && (!Body->CanPlay() || Body->IsBeingExecuted())) MotionLeft = 0.0f;
		MotionLeft -= DeltaTime;
		// 걷기 시작하면 상체만 하는 모션은 다리를 걷기에 돌려줍니다
		const bool bUpperOnly = StrangeMotions.IsValidIndex(MotionIndex) && StrangeMotions[MotionIndex].bUpperBodyWhileMoving
			&& Pawn->GetVelocity().Size2D() > StrangeMotionMoveSpeed;
		MotionUpperOnly = FMath::FInterpConstantTo(MotionUpperOnly, bUpperOnly ? 1.0f : 0.0f, DeltaTime, 4.0f);
		if (MotionLeft <= 0.0f)
		{
			MotionIndex = INDEX_NONE;
			if (MotionPoseMesh) MotionPoseMesh->Stop();
		}
	}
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
			ServerShareGlimpse(nullptr, nullptr, FVector::ZeroVector, 0.0f);
		}
	}

	// 동료가 괴물로 보였다 돌아왔다 합니다
	if (FlickerLeft > 0.0f)
	{
		FlickerLeft -= DeltaTime;
		FlickerPhaseLeft -= DeltaTime;
		if (FlickerLeft <= 0.0f || !bCanPlay || !FlickerTeammate.IsValid()) { StopTeammateFlicker(); ServerShareFlicker(nullptr, nullptr, 0); }
		else if (FlickerPhaseLeft <= 0.0f)
		{
			SetTeammateAsMonster(!bFlickerShowingMonster);
			ServerShareFlicker(FlickerTeammate.Get(), FlickerClass, bFlickerShowingMonster ? 2 : 1);
			// 처음 괴물로 보일 때 그 괴물 소리가 한 번 납니다
			if (bFlickerShowingMonster && !bFlickerCried && FlickerTeammate.IsValid()) { bFlickerCried = true; PlayLookalikeSound(FlickerClass, FlickerTeammate->GetActorLocation()); }
			FlickerPhaseLeft = bFlickerShowingMonster ? FMath::FRandRange(FlickerMonsterMin, FlickerMonsterMax) : FMath::FRandRange(FlickerNormalMin, FlickerNormalMax);
		}
	}
}

bool UFearSymptomComponent::IsSpectatedHere() const
{
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	return Player && !Player->IsLocallyControlled() && Player->GetFirstPersonViewer();
}

void UFearSymptomComponent::PlayLookalikeSound(TSubclassOf<AMonsterBase> Class, const FVector& Location)
{
	if (USoundBase* Cry = AMonsterBase::GetLookalikeSound(Class))
		UGameplayStatics::PlaySoundAtLocation(this, Cry, Location, LookalikeSoundVolume, FMath::FRandRange(0.94f, 1.04f), 0.0f, MakeAttenuation(2500.0f));
}

void UFearSymptomComponent::ServerShareGlimpse_Implementation(TSubclassOf<AMonsterBase> Class, ACharacter* Mate, FVector Location, float Yaw)
{
	MulticastShareGlimpse(Class, Mate, Location, Yaw);
}

void UFearSymptomComponent::MulticastShareGlimpse_Implementation(TSubclassOf<AMonsterBase> Class, ACharacter* Mate, FVector Location, float Yaw)
{
	// 관전하는 화면에서는 주인이 보낸 대로만 나타나고 사라집니다
	if (AActor* Old = Glimpse.Get()) { if (!GetOwner<APawn>() || !GetOwner<APawn>()->IsLocallyControlled()) { Old->Destroy(); Glimpse.Reset(); } }
	if ((!Class && !Mate) || !IsSpectatedHere()) return;
	float HalfHeight = 0.0f;
	if (AActor* Actor = SpawnLookalike(Class, FTransform(FRotator(0.0f, Yaw, 0.0f), Location), HalfHeight, true, Mate))
	{
		Actor->SetActorLocation(Location);
		Glimpse = Actor;
		if (Class) PlayLookalikeSound(Class, Location);
	}
}

void UFearSymptomComponent::ServerShareFlicker_Implementation(APawn* Teammate, TSubclassOf<AMonsterBase> Class, uint8 Look)
{
	MulticastShareFlicker(Teammate, Class, Look);
}

void UFearSymptomComponent::MulticastShareFlicker_Implementation(APawn* Teammate, TSubclassOf<AMonsterBase> Class, uint8 Look)
{
	const APawn* Pawn = GetOwner<APawn>();
	if (Pawn && Pawn->IsLocallyControlled()) return;
	if (Look == 0 || !Teammate || !IsSpectatedHere()) { StopTeammateFlicker(); return; }
	if (!FlickerMonster.IsValid() || FlickerTeammate.Get() != Teammate)
	{
		StopTeammateFlicker();
		float HalfHeight = 0.0f;
		AActor* Monster = SpawnLookalike(Class, Teammate->GetActorTransform(), HalfHeight, false);
		if (!Monster) return;
		Monster->AttachToActor(Teammate, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Monster->SetActorRelativeLocation(FVector(0.0f, 0.0f, HalfHeight - Teammate->GetRootComponent()->Bounds.BoxExtent.Z));
		Monster->SetActorHiddenInGame(true);
		FlickerTeammate = Teammate;
		FlickerMonster = Monster;
		bFlickerShowingMonster = false;
		bFlickerCried = false;
	}
	const bool bMonster = Look == 2;
	if (bMonster != bFlickerShowingMonster) SetTeammateAsMonster(bMonster);
	if (bMonster && !bFlickerCried) { bFlickerCried = true; PlayLookalikeSound(Class, Teammate->GetActorLocation()); }
}

void UFearSymptomComponent::ServerShareStep_Implementation(FVector At, int32 Index)
{
	MulticastShareStep(At, Index);
}

void UFearSymptomComponent::MulticastShareStep_Implementation(FVector At, int32 Index)
{
	if (!IsSpectatedHere() || !PhantomStepSounds.IsValidIndex(Index)) return;
	UGameplayStatics::PlaySoundAtLocation(this, PhantomStepSounds[Index], At, PhantomStepVolume * 0.9f, 1.0f, 0.0f, MakeAttenuation(2000.0f));
}
