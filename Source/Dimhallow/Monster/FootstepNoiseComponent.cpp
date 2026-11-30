#include "Monster/FootstepNoiseComponent.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "MapGen/EdgeFieldDeathZone.h"
#include "EngineUtils.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "TimerManager.h"

namespace
{
	/** Adds a ground with its steps, loaded from /Game/Audio/Footstep/FS_<Name>_01, _02, ... */
	void AddSurface(TArray<FFootstepSurfaceSounds>& Out, const TCHAR* Name, int32 Count, TArray<FString> Keywords)
	{
		FFootstepSurfaceSounds& Surface = Out.AddDefaulted_GetRef();
		Surface.Surface = Name;
		Surface.Keywords = MoveTemp(Keywords);
		for (int32 Index = 1; Index <= Count; ++Index)
		{
			const FString Path = FString::Printf(TEXT("/Game/Audio/Footstep/FS_%s_%02d.FS_%s_%02d"), Name, Index, Name, Index);
			ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
			if (Step.Succeeded()) Surface.Sounds.Add(Step.Object);
		}
	}
}

UFootstepNoiseComponent::UFootstepNoiseComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// dirt on the landscape, grass in the edge field; on anything unknown the ground under it or the last known one, stone if none. Concrete sounds like stone, hay like grass
	AddSurface(SurfaceSounds, TEXT("Dirt"), 2, { TEXT("Dirt"), TEXT("Soil"), TEXT("Mud"), TEXT("Ground"), TEXT("Earth") });
	AddSurface(SurfaceSounds, TEXT("Grass"), 1, { TEXT("Grass"), TEXT("Reed"), TEXT("Field"), TEXT("Hay"), TEXT("Straw") });
	AddSurface(SurfaceSounds, TEXT("Gravel"), 4, { TEXT("Gravel"), TEXT("Pebble") });
	AddSurface(SurfaceSounds, TEXT("Wood"), 4, { TEXT("Wood"), TEXT("Plank"), TEXT("Floor"), TEXT("Board"), TEXT("Log") });
	AddSurface(SurfaceSounds, TEXT("Stone"), 6, { TEXT("Stone"), TEXT("Rock"), TEXT("Flagstone"), TEXT("Concrete"), TEXT("Church"), TEXT("Brick") });
	AddSurface(SurfaceSounds, TEXT("Metal"), 6, { TEXT("Metal"), TEXT("Iron"), TEXT("Steel"), TEXT("Rust"), TEXT("Galv"), TEXT("Junk"), TEXT("Tin") });
}

void UFootstepNoiseComponent::BeginPlay()
{
	Super::BeginPlay();

	// every machine works out the footsteps for itself from the owner's movement, so the sound needs no networking
	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UFootstepNoiseComponent::ReportFootstep, IdleCheckInterval, false);

	// the movement mode replicates to every machine, so each hears the landing for itself
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->MovementModeChangedDelegate.AddUniqueDynamic(this, &UFootstepNoiseComponent::OnMovementModeChanged);
	}
}

void UFootstepNoiseComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// the world can already be gone when the actor is torn down from the editor, such as when its asset is reloaded
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(NoiseTimer);
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->MovementModeChangedDelegate.RemoveDynamic(this, &UFootstepNoiseComponent::OnMovementModeChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void UFootstepNoiseComponent::ReportFootstep()
{
	AActor* Owner = GetOwner();

	// walking and running step at their own pace, so the next step is scheduled from here every time
	float NextStepDelay = IdleCheckInterval;

	if (CanMakeFootsteps())
	{
		const float SpeedSquared = Owner->GetVelocity().SizeSquared2D();

		if (SpeedSquared >= FMath::Square(MinSpeed))
		{
			NextStepDelay = NoiseInterval;

			// let players hear it
			PlayStep(FootstepSound, NoiseRadius, SoundVolume);

			// monsters only listen on the server
			if (Owner->HasAuthority())
			{
				if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
				{
					Subsystem->ReportSound(Owner->GetActorLocation(), NoiseRadius, Owner, EMonsterSoundKind::Footstep);
				}
			}
		}
		else if (SpeedSquared >= FMath::Square(WalkMinSpeed))
		{
			NextStepDelay = WalkInterval;

			// walking is only for players to hear. Monsters are never told about it
			PlayStep(WalkSound, WalkSoundRadius, WalkSoundVolume);
		}
	}

	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UFootstepNoiseComponent::ReportFootstep, FMath::Max(NextStepDelay, 0.05f), false);
}

bool UFootstepNoiseComponent::CanMakeFootsteps() const
{
	const AActor* Owner = GetOwner();

	// no footsteps in the air
	const ACharacter* Character = Cast<ACharacter>(Owner);

	if (Character && !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}

	// the dead make no noise
	const UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>();

	return !Health || !Health->IsDead();
}

const FFootstepSurfaceSounds* UFootstepNoiseComponent::FindGround() const
{
	if (SurfaceSounds.Num() == 0)
	{
		return nullptr;
	}

	const AActor* Owner = GetOwner();
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Start = Owner->GetActorLocation();
	const FVector End = Start - FVector(0.0f, 0.0f, HalfHeight + GroundTraceDepth);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FootstepGround), true, Owner);
	Params.bReturnPhysicalMaterial = true;
	Params.bReturnFaceIndex = true;
	FHitResult Hit;

	// 알 수 없는 물체(나무 그루터기, 이름 없는 소품 등)를 밟았으면 그것을 빼고 그 아래를 다시 봐서, 밑에 깔린 바닥 소리를 냅니다
	FVector TraceEnd = End;
	for (int32 Layer = 0; Layer <= UnknownGroundLayers; ++Layer)
	{
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, TraceEnd, ECC_Visibility, Params)) break;
		if (const FFootstepSurfaceSounds* Found = ClassifyGround(Hit))
		{
			LastKnownSurface = Found->Surface;
			return Found;
		}
		Params.AddIgnoredComponent(Hit.GetComponent());
		TraceEnd = FVector(End.X, End.Y, FMath::Min(End.Z, Hit.ImpactPoint.Z - UnknownGroundSeeThrough));
	}

	// 그래도 모르면 마지막으로 알아낸 바닥을 이어서 씁니다(공중에 떠 있을 때도). 처음부터 모르면 기본 바닥(돌)입니다
	if (const FFootstepSurfaceSounds* Last = FindSurface(LastKnownSurface)) return Last;
	return GetDefaultGround();
}

const FFootstepSurfaceSounds* UFootstepNoiseComponent::ClassifyGround(const FHitResult& Hit) const
{
	auto Match = [this](const FString& Name) -> const FFootstepSurfaceSounds*
	{
		for (const FFootstepSurfaceSounds& Surface : SurfaceSounds)
		{
			if (Name.Equals(Surface.Surface.ToString(), ESearchCase::IgnoreCase)) return &Surface;
		}
		// the harder grounds are checked first, so MI_Floor_Concrete is stone and MI_Cabin_Metal is metal
		for (int32 Index = SurfaceSounds.Num() - 1; Index >= 0; --Index)
		{
			const FFootstepSurfaceSounds& Surface = SurfaceSounds[Index];
			for (const FString& Keyword : Surface.Keywords)
			{
				if (Name.Contains(Keyword, ESearchCase::IgnoreCase)) return &Surface;
			}
		}
		return nullptr;
	};

	// 1. the Physical Surface the floor was given
	const UPhysicalMaterial* Physical = Hit.PhysMaterial.Get();
	if (Physical && Physical->SurfaceType != SurfaceType_Default)
	{
		for (const FPhysicalSurfaceName& Named : UPhysicsSettings::Get()->PhysicalSurfaces)
		{
			if (Named.Type == Physical->SurfaceType)
			{
				if (const FFootstepSurfaceSounds* Found = Match(Named.Name.ToString())) return Found;
			}
		}
	}

	// 외곽 갈대밭(플레이 영역 밖)은 풀 소리입니다. 갈대·풀 메시는 충돌이 없어 발밑이 그 아래 지형으로 잡히기 때문에 위치로 정합니다
	if (!bLookedForEdgeField)
	{
		bLookedForEdgeField = true;
		for (TActorIterator<AEdgeFieldDeathZone> It(GetWorld()); It; ++It)
		{
			EdgeField = *It;
			break;
		}
	}
	if (const AEdgeFieldDeathZone* Field = EdgeField.Get(); Field && !Field->IsInsidePlayArea(Hit.ImpactPoint))
	{
		if (const FFootstepSurfaceSounds* Found = FindSurface(EdgeFieldSurface)) return Found;
	}

	// 2. what the floor's material is called, such as MI_Cabin_FloorBoards or MI_Church_Stone
	if (const UPrimitiveComponent* Component = Hit.GetComponent())
	{
		int32 Section = 0;
		const UMaterialInterface* Material = Hit.FaceIndex != INDEX_NONE ? Component->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
		if (!Material) Material = Component->GetMaterial(0);
		if (Material)
		{
			if (const FFootstepSurfaceSounds* Found = Match(Material->GetName())) return Found;
		}
	}
	if (Physical && Physical != GEngine->DefaultPhysMaterial)
	{
		if (const FFootstepSurfaceSounds* Found = Match(Physical->GetName())) return Found;
	}

	// 3. the landscape is the forest floor
	if (const UPrimitiveComponent* Component = Hit.GetComponent(); Component && Component->IsA<ULandscapeHeightfieldCollisionComponent>())
	{
		if (const FFootstepSurfaceSounds* Found = FindSurface(LandscapeSurface)) return Found;
	}
	return nullptr;
}

const FFootstepSurfaceSounds* UFootstepNoiseComponent::FindSurface(FName Name) const
{
	for (const FFootstepSurfaceSounds& Surface : SurfaceSounds)
	{
		if (Surface.Surface == Name) return &Surface;
	}
	return nullptr;
}

const FFootstepSurfaceSounds* UFootstepNoiseComponent::GetDefaultGround() const
{
	if (SurfaceSounds.Num() == 0) return nullptr;
	const FFootstepSurfaceSounds* Found = FindSurface(DefaultSurface);
	return Found ? Found : &SurfaceSounds[0];
}

FName UFootstepNoiseComponent::GetGroundSurface() const
{
	const FFootstepSurfaceSounds* Ground = FindGround();
	return Ground ? Ground->Surface : NAME_None;
}

void UFootstepNoiseComponent::PlayStep(USoundBase* Fallback, float Radius, float Volume)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const FFootstepSurfaceSounds* Ground = FindGround();
	USoundBase* Sound = Ground && Ground->Sounds.Num() > 0 ? Ground->Sounds[FMath::RandRange(0, Ground->Sounds.Num() - 1)].Get() : Fallback;

	// a ground with no steps of its own falls back to the default ground's
	const FFootstepSurfaceSounds* Default = GetDefaultGround();
	if (!Sound && Default && Default->Sounds.Num() > 0)
	{
		Sound = Default->Sounds[FMath::RandRange(0, Default->Sounds.Num() - 1)];
	}
	if (!Sound)
	{
		return;
	}

	const AActor* Owner = GetOwner();
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Owner->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight), FRotator::ZeroRotator,
		Volume, 1.0f + FMath::FRandRange(-PitchVariation, PitchVariation), 0.0f, Attenuation);
}

void UFootstepNoiseComponent::OnMovementModeChanged(ACharacter* Character, EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	if (!Character || !GetWorld())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Character->GetCharacterMovement()->MovementMode == MOVE_Falling)
	{
		FallStartTime = Now;
		return;
	}

	// back on the ground after a jump or a fall long enough to count: one loud step on the ground it landed on
	if (PrevMovementMode == MOVE_Falling && Character->GetCharacterMovement()->IsMovingOnGround() && FallStartTime >= 0.0f
		&& Now - FallStartTime >= LandingMinAirTime && CanMakeFootsteps())
	{
		PlayStep(FootstepSound, NoiseRadius, SoundVolume * LandingVolume);
	}
	FallStartTime = -1.0f;
}
