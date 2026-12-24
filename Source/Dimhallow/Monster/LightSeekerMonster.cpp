#include "Monster/LightSeekerMonster.h"
#include "Items/MonsterDropItem.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Monster/HealthComponent.h"
#include "DimhallowCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Sound/SoundBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

ALightSeekerMonster::ALightSeekerMonster()
{
	// 쉘터의 큰 리프트에서 시체가 팔리는 값. 잡기 어려운 괴물일수록 비쌉니다
	CorpseValue = 200;
	// 죽은 자리 옆에 떨어지는 전리품. 판매 리프트에서 팔 수 있습니다
	DropItemClass = ALightSeekerEyeItem::StaticClass();
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/LightSeeker/SK_LightSeeker.SK_LightSeeker"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnimation(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Run2.A_LightSeeker_Run2"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));
	}

	if (RunAnimation.Succeeded())
	{
		MoveAnimation = RunAnimation.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Walking.A_LightSeeker_Walking"));

	if (WalkAnim.Succeeded())
	{
		WalkAnimation = WalkAnim.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Idle.A_LightSeeker_Idle"));

	if (IdleAnim.Succeeded())
	{
		IdleAnimation = IdleAnim.Object;
	}

	// 맞으면 휘청이며 뒷걸음질칩니다(믹사모 좀비 피격 모션, 뿌리 이동은 지우고 몸을 직접 물러나게 합니다)
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Hit.A_LightSeeker_Hit"));
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;
	// 맞으면 짧게 신음하고, 죽을 때는 포효를 늘여 길게 울부짖습니다
	static ConstructorHelpers::FObjectFinder<USoundBase> HurtCry(TEXT("/Game/Audio/Monster/LightSeeker/LS_Hit.LS_Hit"));
	if (HurtCry.Succeeded()) HitSound = HurtCry.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DeathCry(TEXT("/Game/Audio/Monster/LightSeeker/LS_Death.LS_Death"));
	if (DeathCry.Succeeded()) DeathSound = DeathCry.Object;
	HitReactRate = 1.4f;
	HitReactDuration = 1.5f;
	HitStepBack = 60.0f;
	HitStepDelay = 0.2f;
	HitStepTime = 0.8f;

	static ConstructorHelpers::FObjectFinder<USoundBase> Roar(TEXT("/Game/Audio/Monster/LightSeeker/LS_Roar.LS_Roar"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Audio/Monster/LightSeeker/LS_Attack.LS_Attack"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Execute(TEXT("/Game/Audio/Monster/LightSeeker/LS_Execute.LS_Execute"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Bite(TEXT("/Game/Audio/Monster/LightSeeker/LS_ExecuteBite.LS_ExecuteBite"));
	if (Roar.Succeeded()) AlertSound = Roar.Object;
	if (Swing.Succeeded()) AttackSound = Swing.Object;
	if (Execute.Succeeded()) ExecuteSound = Execute.Object;
	// this execution sound is the jump scare shriek, so it is turned down like the others' shrieks
	ExecuteSoundVolume = 0.85f;
	if (Bite.Succeeded()) ExecuteBiteSound = Bite.Object;

	// M_LightSeeker lights up the red eye on its texture through EyeGlow
	bGlowingEyes = true;
	EyeLocation = FVector(0.0f, 38.0f, 157.0f);

	// dimmer than the default, and only seen from about as far as a flashlight reaches
	EyeGlowIntensity = 15.0f;
	EyeLightIntensity = 1.0f;
	EyeShowDistance = 1500.0f;
	EyeShowFadeDistance = 300.0f;

	// claws swiped across in front, from the Mixamo zombie swipe retargeted onto this body
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Attack.A_LightSeeker_Attack"));

	if (AttackAnim.Succeeded())
	{
		AttackAnimation = AttackAnim.Object;
	}

	// grabs the caught player by the shoulders and bites the head, from the Mixamo zombie headbutt with the head held still
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ExecuteAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Execute.A_LightSeeker_Execute"));

	if (ExecuteAnim.Succeeded())
	{
		ExecuteAnimation = ExecuteAnim.Object;
	}
	// 한 대에 체력 전부: 맞으면 바로 처형입니다
	AttackDamage = 100.0f;

	BodyScale = 1.37f;

	// the face light during the execution read too bright through the screen shader, so it is a little dimmer than the default
	ExecuteFaceLightIntensity = 15.0f;

	// the body came with a bone chain from the neck through the skull and down the tongue
	HeadBone = TEXT("Bone_023");

	// the walk and the idle clench the right hand; the left already hangs open
	WalkRelaxedHands = { TEXT("hand_r") };
	TongueBones = { TEXT("Bone_021"), TEXT("Bone_020"), TEXT("Bone_019") };
}

void ALightSeekerMonster::UpdateState()
{
	// attacks always play out in full
	if (IsAttacking())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// the alert plays out in full before the hunt goes on
	if (IsAlerting())
	{
		if (Now < AlertEndTime)
		{
			return;
		}

		// the hunt is on even if the light went out while roaring: head for where it was
		SetState(EMonsterState::Chase);
		bHasGoal = true;
		GoalLocation = AlertLocation;
		ProjectToNav(GoalLocation);
	}

	TArray<const ULightSourceComponent*> Perceived;
	TSet<const ULightSourceComponent*> ShiningOnUs;
	UpdatePerceivedLights(Perceived, ShiningOnUs);

	// calm and noticing a light for the first time: stop, snap the head round to it and roar before setting off
	if ((GetState() == EMonsterState::Wander || GetState() == EMonsterState::Linger) && Perceived.Num() > 0)
	{
		const ULightSourceComponent* Closest = Perceived[0];

		for (const ULightSourceComponent* Light : Perceived)
		{
			if (FVector::DistSquared(Light->GetSourceLocation(), GetActorLocation()) < FVector::DistSquared(Closest->GetSourceLocation(), GetActorLocation()))
			{
				Closest = Light;
			}
		}

		StartAlert(Closest->GetSourceLocation());
		return;
	}

	// has our light gone out or been destroyed? we still head for where it was, unless another light takes over below
	const ULightSourceComponent* Target = TargetLight.Get();

	if (!TargetLight.IsExplicitlyNull() && (!Target || !Target->IsLightOn() || !IsLightSourceRelevant(Target)))
	{
		DropTargetLight();
		Target = nullptr;
	}

	// a decoy like a burning flare beats everything, players included. Once we're on one we stay on it until it goes out
	const ULightSourceComponent* Decoy = Target && Target->bDecoy ? Target : FindClosestDecoy(Perceived);

	if (Decoy && TickDecoy(Decoy, ShiningOnUs.Contains(Decoy)))
	{
		return;
	}

	if (Target && Target->bDecoy)
	{
		Target = nullptr;
	}

	// a lit player in sight comes before any other light
	UpdateChaseTarget();

	if (const APawn* Player = ChaseTarget.Get())
	{
		// whatever light brought us here, we're done with it
		bHasGoal = false;
		DropTargetLight();

		bSearchingPlayer = true;
		LastPlayerLocation = Player->GetActorLocation();

		SetDebugTarget(LastPlayerLocation);

		if (FVector::Dist(GetActorLocation(), LastPlayerLocation) <= AttackStartRange)
		{
			StartAttack(LastPlayerLocation);
		}
		else
		{
			SetState(EMonsterState::Chase);
			MoveToward(LastPlayerLocation, ChaseSpeed, AttackStartRange * 0.5f);
		}

		return;
	}

	// lost them in the dark? look where we last saw them, then hang around there
	if (bSearchingPlayer)
	{
		SetState(EMonsterState::Chase);
		SetDebugTarget(LastPlayerLocation);

		const bool bArrived = FVector::Dist2D(GetActorLocation(), LastPlayerLocation) <= LightArrivalRadius;

		if (bArrived || !MoveToward(LastPlayerLocation, ChaseSpeed, LightArrivalRadius * 0.5f))
		{
			bSearchingPlayer = false;
			ClearDebugTarget();
			StartLinger();
		}

		return;
	}

	// no light to go after? take the one we perceived first out of those around right now.
	// while our light stays on we never get here, so other lights can't pull us away from it
	if (!Target)
	{
		float EarliestTime = TNumericLimits<float>::Max();

		for (const ULightSourceComponent* Light : Perceived)
		{
			// decoys are handled above. One we get here with is out of reach
			if (Light->bDecoy)
			{
				continue;
			}

			const float* FirstPerceived = FirstPerceivedTimes.Find(Light);

			if (FirstPerceived && *FirstPerceived < EarliestTime)
			{
				EarliestTime = *FirstPerceived;
				Target = Light;
			}
		}

		if (Target)
		{
			TargetLight = Target;
			bTargetLitUs = false;
			bLingerAfterAttack = false;
		}
	}

	// remember where our light is for as long as we can perceive it
	const bool bTargetPerceived = Target && Perceived.Contains(Target);

	if (bTargetPerceived)
	{
		bHasGoal = true;
		bTargetCarried = IsCarriedLight(Target);

		GoalLocation = Target->GetSourceLocation();
		ProjectToNav(GoalLocation);

		if (ShiningOnUs.Contains(Target))
		{
			bTargetLitUs = true;
		}
	}

	// go to where we remember the light being
	if (bHasGoal)
	{
		SetState(EMonsterState::Chase);
		SetDebugTarget(GoalLocation);

		// the light is behind a closed door: go and pound on it
		if (GoKnockOnDoorInto(GoalLocation))
		{
			return;
		}

		const float Speed = bTargetLitUs ? LitChaseSpeed : ChaseSpeed;
		const bool bArrived = FVector::Dist2D(GetActorLocation(), GoalLocation) <= LightArrivalRadius;

		if (bArrived || !MoveToward(GoalLocation, Speed, LightArrivalRadius * 0.5f))
		{
			bHasGoal = false;

			// a light set in the world: chase whoever is standing in it, or move on without attacking
			if (!bTargetCarried)
			{
				if (APawn* Player = Target ? FindPlayerLitBy(Target) : nullptr)
				{
					// remember where they are, so losing them right away sends us searching instead of back to this light
					ChaseTarget = Player;
					bSearchingPlayer = true;
					LastPlayerLocation = Player->GetActorLocation();
					DropTargetLight();
					return;
				}

				if (Target)
				{
					// ignored even with bIgnoreAfterAttack off. Otherwise we'd keep coming back and circle it for as long as it's on
					IgnoreEmptyLight(Target);
					DropTargetLight();
				}

				ClearDebugTarget();
				StartLinger();
				return;
			}

			if (!Target)
			{
				// the light went out on the way here
				bLingerAfterAttack = true;
			}
			else if (Target->bIgnoreAfterAttack)
			{
				// done with this light for a while. Hang around unless it drove us here by shining on us
				bLingerAfterAttack = !bTargetLitUs;

				IgnoreLight(Target);
				DropTargetLight();
			}
			else if (!bTargetPerceived)
			{
				// still on, but it's not where we last perceived it. Give up on it
				bLingerAfterAttack = true;

				DropTargetLight();
			}

			// strike at where we remember the carried light being, even if it has moved or gone out since
			StartAttack(GoalLocation);
		}

		return;
	}

	ClearDebugTarget();

	// just attacked a light we've lost? hang around where it was
	if (bLingerAfterAttack)
	{
		bLingerAfterAttack = false;
		StartLinger();
	}

	if (GetState() == EMonsterState::Linger && Now < LingerEndTime)
	{
		TickWanderAround(LingerCenter, LingerRadius);
		return;
	}

	// no light around
	SetState(EMonsterState::Wander);
	TickWander();
}

void ALightSeekerMonster::OnGaveUpDoor()
{
	// 문 뒤가 어둡고 조용해서 떠납니다. 그 빛이 다시 보이면 처음부터 새로 찾아옵니다
	bHasGoal = false;
	bSearchingPlayer = false;
	bLingerAfterAttack = false;
	DropTargetLight();
}

void ALightSeekerMonster::StartLinger()
{
	SetState(EMonsterState::Linger);

	LingerCenter = GetActorLocation();
	LingerEndTime = GetWorld()->GetTimeSeconds() + LingerDuration;
}

const ULightSourceComponent* ALightSeekerMonster::FindClosestDecoy(const TArray<const ULightSourceComponent*>& Perceived) const
{
	const ULightSourceComponent* Closest = nullptr;
	float ClosestDistSq = TNumericLimits<float>::Max();

	for (const ULightSourceComponent* Light : Perceived)
	{
		const float DistSq = Light->bDecoy ? FVector::DistSquared(GetActorLocation(), Light->GetSourceLocation()) : ClosestDistSq;

		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			Closest = Light;
		}
	}

	return Closest;
}

bool ALightSeekerMonster::TickDecoy(const ULightSourceComponent* Decoy, bool bShiningOnUs)
{
	// whoever and whatever we were after, the decoy takes over
	ChaseTarget = nullptr;
	bSearchingPlayer = false;
	bHasGoal = false;
	bLingerAfterAttack = false;
	bTargetCarried = false;
	TargetLight = Decoy;

	if (bShiningOnUs)
	{
		bTargetLitUs = true;
	}

	const FVector DecoyLocation = Decoy->GetSourceLocation();
	FVector Goal = DecoyLocation;
	ProjectToNav(Goal);

	SetState(EMonsterState::Chase);
	SetDebugTarget(Goal);

	// close enough: strike at it on the run, swinging through and coming back round for the next swing
	if (FVector::Dist2D(GetActorLocation(), Goal) <= FMath::Max(LightArrivalRadius, AttackStartRange))
	{
		StartAttack(DecoyLocation);
		return true;
	}

	if (MoveToward(Goal, bTargetLitUs ? LitChaseSpeed : ChaseSpeed, LightArrivalRadius * 0.5f))
	{
		return true;
	}

	// out of reach, like on a ledge we can't walk to. Leave it for a while instead of standing still
	IgnoredLights.Add(Decoy, GetWorld()->GetTimeSeconds() + LightIgnoreAfterAttack);
	DropTargetLight();
	return false;
}

void ALightSeekerMonster::UpdateChaseTarget()
{
	// keep our target for as long as they stay lit and nothing blocks the view. We can't see them in the dark.
	// a player dodging past us is still tracked, so they can't make us lose them just by getting behind us
	if (const APawn* Current = ChaseTarget.Get())
	{
		if (IsPlayerAlive(Current) && IsPlayerLit(Current) && CanSeePoint(Current->GetActorLocation(), Current, true))
		{
			return;
		}
	}

	ChaseTarget = nullptr;

	TArray<APawn*> VisiblePlayers;
	GetVisiblePlayers(VisiblePlayers);

	float ClosestDistSq = TNumericLimits<float>::Max();

	for (APawn* Player : VisiblePlayers)
	{
		const float DistSq = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());

		if (DistSq < ClosestDistSq && IsPlayerLit(Player))
		{
			ClosestDistSq = DistSq;
			ChaseTarget = Player;
		}
	}
}

APawn* ALightSeekerMonster::FindPlayerLitBy(const ULightSourceComponent* LightSource) const
{
	APawn* Closest = nullptr;
	float ClosestDistSq = TNumericLimits<float>::Max();

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* Player = PC ? PC->GetPawn() : nullptr;

		if (!IsPlayerAlive(Player) || !LightSource->IsActorLit(Player))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());

		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			Closest = Player;
		}
	}

	return Closest;
}

bool ALightSeekerMonster::IsPlayerAlive(const APawn* Player)
{
	if (!Player)
	{
		return false;
	}

	const auto* Character = Cast<ADimhallowCharacter>(Player);
	const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>();

	return (!Character || Character->CanPlay()) && !(Health && Health->IsDead());
}

bool ALightSeekerMonster::IsPlayerLit(const APawn* Player) const
{
	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return false;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		const ULightSourceComponent* Light = WeakSource.Get();

		// a player's own flashlight lights up what's in front of them, not the player. A decoy's light hides whoever stands in it
		if (Light && !Light->bDecoy && Light->GetOwner() && Light->GetOwner()->GetOwner() != Player && Light->IsActorLit(Player))
		{
			return true;
		}
	}

	return false;
}

bool ALightSeekerMonster::IsCarriedLight(const ULightSourceComponent* LightSource)
{
	// held items are owned by the pawn holding them
	const AActor* Owner = LightSource ? LightSource->GetOwner() : nullptr;

	return Owner && Cast<APawn>(Owner->GetOwner()) != nullptr;
}

void ALightSeekerMonster::UpdatePerceivedLights(TArray<const ULightSourceComponent*>& OutPerceived, TSet<const ULightSourceComponent*>& OutShiningOnUs)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// forget lights that have gone out, been destroyed or that we're ignoring. They start over if they come back
	for (auto It = FirstPerceivedTimes.CreateIterator(); It; ++It)
	{
		const ULightSourceComponent* Light = It.Key().Get();

		if (!Light || !Light->IsLightOn() || !IsLightSourceRelevant(Light))
		{
			It.RemoveCurrent();
		}
	}

	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		const ULightSourceComponent* Light = WeakSource.Get();

		if (!Light || !Light->IsLightOn() || !IsLightSourceRelevant(Light))
		{
			continue;
		}

		// a light is perceived when it shines on our body or when we can see its origin
		const bool bShiningOnUs = Light->IsActorLit(this);

		if (!bShiningOnUs && !CanSeeLight(Light))
		{
			continue;
		}

		OutPerceived.Add(Light);

		if (bShiningOnUs)
		{
			OutShiningOnUs.Add(Light);
		}

		if (!FirstPerceivedTimes.Contains(Light))
		{
			FirstPerceivedTimes.Add(Light, Now);
		}
	}
}

void ALightSeekerMonster::DropTargetLight()
{
	FirstPerceivedTimes.Remove(TargetLight);

	TargetLight = nullptr;
}

bool ALightSeekerMonster::CanSeeLight(const ULightSourceComponent* Light) const
{
	const FVector Source = Light->GetSourceLocation();
	if (CanSeePoint(Source, Light->GetOwner(), false, LightSightRange))
	{
		return true;
	}

	// the light itself is hidden (a lamp shade, a shed): seeing where it shines counts too
	if (FVector::DistSquared(Source, GetPawnViewLocation()) > FMath::Square(LightSightRange + Light->GlowSampleDistance))
	{
		return false;
	}

	for (const FVector& Glow : Light->GetGlowPoints())
	{
		if (CanSeePoint(Glow, Light->GetOwner(), false, LightSightRange))
		{
			return true;
		}
	}

	return false;
}

bool ALightSeekerMonster::IsLightSourceRelevant(const ULightSourceComponent* LightSource) const
{
	const float* IgnoreUntil = IgnoredLights.Find(LightSource);

	// Super also throws out the lights inside a safe zone
	return Super::IsLightSourceRelevant(LightSource) && (!IgnoreUntil || GetWorld()->GetTimeSeconds() >= *IgnoreUntil);
}

void ALightSeekerMonster::IgnoreLight(const ULightSourceComponent* LightSource)
{
	// some lights, like a player's flashlight, are never ignored
	if (LightSource && LightSource->bIgnoreAfterAttack)
	{
		IgnoredLights.Add(LightSource, GetWorld()->GetTimeSeconds() + LightIgnoreAfterAttack);
	}
}

void ALightSeekerMonster::IgnoreEmptyLight(const ULightSourceComponent* LightSource)
{
	const float IgnoreUntil = GetWorld()->GetTimeSeconds() + EmptyLightIgnoreDuration;
	IgnoredLights.Add(LightSource, IgnoreUntil);

	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return;
	}

	// a generator or an exit has several lamps. Without this we'd walk from one to the next and still circle the same spot
	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		const ULightSourceComponent* Light = WeakSource.Get();

		if (Light && Light != LightSource && !Light->bDecoy && !IsCarriedLight(Light)
			&& FVector::DistSquared(Light->GetSourceLocation(), LightSource->GetSourceLocation()) <= FMath::Square(EmptyLightIgnoreRadius))
		{
			IgnoredLights.Add(Light, IgnoreUntil);
		}
	}
}
