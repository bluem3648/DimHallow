#include "Items/ShotgunItem.h"
#include "DimhallowCharacter.h"
#include "EngineUtils.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Items/ShotgunTracer.h"
#include "Monster/MonsterBase.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

AShotgunItem::AShotgunItem()
{
	// 바닥에서 물리로 움직일 때의 무게(샷건)
	ItemMassKg = 3.5f;
	InteractionText = NSLOCTEXT("Item", "PickupShotgun", "샷건 줍기");
	DisplayName = NSLOCTEXT("Item", "Shotgun", "샷건");
	bMetal = true;
	// 오른손으로 나무 손잡이만 쥡니다. 왼손은 다른 아이템을 들 때처럼 둡니다.
	bHeldWithBothHands = false;

	// 총열은 경첩 핀이 피벗인 별도 메시라, 장전할 때 그 축으로 꺾입니다.
	BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
	BarrelMesh->SetupAttachment(ItemMesh);
	// 바닥에 놓인 샷건의 충돌과 줍기 판정은 몸통이 맡습니다. 총열까지 막으면 버릴 때 발밑에서 캐릭터를 밀어 올립니다.
	BarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BarrelMesh->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultFire(TEXT("/Game/Audio/Weapon/shoot.shoot"));
	if (DefaultFire.Succeeded()) FireSound = DefaultFire.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultDryFire(TEXT("/Game/Audio/Weapon/DryFire.DryFire"));
	if (DefaultDryFire.Succeeded()) DryFireSound = DefaultDryFire.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultReload(TEXT("/Game/Audio/Weapon/RELOAD.RELOAD"));
	if (DefaultReload.Succeeded()) ReloadSound = DefaultReload.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultFlash(TEXT("/Game/NiagaraExamples/FX_Weapons/MuzzleFlashes/NS_MuzzleFlash.NS_MuzzleFlash"));
	if (DefaultFlash.Succeeded()) MuzzleFlashEffect = DefaultFlash.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultTracer(TEXT("/Game/NiagaraExamples/FX_Weapons/Trails/NS_BulletTracer.NS_BulletTracer"));
	if (DefaultTracer.Succeeded()) TracerEffect = DefaultTracer.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultImpact(TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Concrete.NS_Impact_Concrete"));
	if (DefaultImpact.Succeeded()) ImpactEffect = DefaultImpact.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultMonsterHit(TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Wood.NS_Impact_Wood"));
	if (DefaultMonsterHit.Succeeded()) MonsterHitEffect = DefaultMonsterHit.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DefaultImmuneHit(TEXT("/Game/NiagaraExamples/FX_Sparks/NS_Spark_Burst.NS_Spark_Burst"));
	if (DefaultImmuneHit.Succeeded()) ImmuneHitEffect = DefaultImmuneHit.Object;
}

void AShotgunItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShotgunItem, LoadedShells);
	DOREPLIFETIME(AShotgunItem, ReloadStartTime);
	DOREPLIFETIME(AShotgunItem, ReloadingShells);
	DOREPLIFETIME(AShotgunItem, EjectedShells);
}

FText AShotgunItem::GetSlotLabel() const
{
	// 예비탄은 소유자 인벤토리에 있으며 소유자 화면에만 복제됩니다.
	const UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr;
	return WithShockLabel(FText::Format(NSLOCTEXT("Item", "ShotgunLabel", "{0} ({1} / {2})"), GetLeveledName(),
		FText::AsNumber(LoadedShells), FText::AsNumber(Inventory ? Inventory->GetReserveShells() : 0)));
}

void AShotgunItem::StartUse()
{
	if (!HasAuthority() || !IsValid(Holder)) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastFireTime < FireInterval || ReloadStartTime >= 0.0) return;
	if (LoadedShells <= 0)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shotgun][Server] %s empty"), *GetNameSafe(Holder));
		PlayItemSound(DryFireSound);
		return;
	}

	LastFireTime = Now;
	--LoadedShells;
	ForceNetUpdate();

	// 클라이언트가 보낸 방향을 쓰지 않고 서버가 아는 소유자의 시점과 조준 방향으로 판정합니다.
	const FVector Start = Holder->GetPawnViewLocation();
	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	TArray<FVector_NetQuantize> Ends;
	TArray<FVector_NetQuantizeNormal> Normals;
	TArray<uint8> HitKinds;
	const TMap<AActor*, FShotgunPelletHits> Hits = TracePellets(Start, Direction, &Ends, &Normals, &HitKinds);
	MulticastShotEffects(Start, Ends, Normals, HitKinds);

	// 산탄마다 데미지를 주면 OnHit가 여러 번 불리므로, 맞은 액터마다 맞은 산탄 수만큼 합쳐 한 번만 줍니다.
	// 쏜 플레이어의 컨트롤러를 넘겨야 총 피격 괴물이 그 반대쪽으로 도망갑니다.
	for (const TPair<AActor*, FShotgunPelletHits>& Pair : Hits)
	{
		UGameplayStatics::ApplyPointDamage(Pair.Key, Damage * ForUpgrade(UpgradeDamageScale) * Pair.Value.Count, Direction, Pair.Value.FirstHit,
			Holder->GetController(), this, UDamageType::StaticClass());
		UE_LOG(LogDimhallow, Log, TEXT("[Shotgun][Server] %s hit %s with %d / %d pellets"),
			*GetNameSafe(Holder), *GetNameSafe(Pair.Key), Pair.Value.Count, PelletCount);
	}

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->ReportSound(Start, NoiseRadius, Holder, EMonsterSoundKind::Gunshot);
	}

	UE_LOG(LogDimhallow, Log, TEXT("[Shotgun][Server] %s fired / actors hit: %d / loaded: %d"),
		*GetNameSafe(Holder), Hits.Num(), LoadedShells);
}

TArray<FVector> AShotgunItem::MakePelletDirections(const FVector& Direction) const
{
	TArray<FVector> Directions;
	Directions.Reserve(PelletCount);

	// 가운데 한 발은 조준점으로 가므로 운이 나빠도 조준한 곳은 맞습니다.
	Directions.Add(Direction);

	// 나머지는 원뿔 둘레에 고르게 놓고 조금씩 흔듭니다. 완전 랜덤이면 한쪽으로 몰려 구멍이 생깁니다.
	const int32 RingCount = PelletCount - 1;
	if (RingCount <= 0) return Directions;

	FVector Up, Right;
	Direction.FindBestAxisVectors(Up, Right);
	const float Step = UE_TWO_PI / RingCount;
	const float BaseRoll = FMath::FRand() * UE_TWO_PI;
	for (int32 i = 0; i < RingCount; ++i)
	{
		const float Roll = BaseRoll + Step * (i + FMath::FRandRange(-0.5f, 0.5f) * SpreadJitter);
		const float Angle = FMath::DegreesToRadians(SpreadAngle) * (1.0f - FMath::FRand() * SpreadJitter);
		const FVector Offset = Up * FMath::Cos(Roll) + Right * FMath::Sin(Roll);
		Directions.Add((Direction * FMath::Cos(Angle) + Offset * FMath::Sin(Angle)).GetSafeNormal());
	}
	return Directions;
}

TMap<AActor*, FShotgunPelletHits> AShotgunItem::TracePellets(const FVector& Start, const FVector& Direction, TArray<FVector_NetQuantize>* OutEnds, TArray<FVector_NetQuantizeNormal>* OutNormals, TArray<uint8>* OutHitKinds) const
{
	// 괴물 캡슐은 Visibility 채널에 맞지 않으므로 오브젝트 타입으로 검사합니다.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ShotgunShot), false, Holder);
	QueryParams.AddIgnoredActor(this);
	// 동료도 맞습니다(팀킬). 맞은 산탄 수만큼 체력이 깎이고 0이면 기절합니다. 이미 쓰러진 사람은 지나쳐 뒤를 맞힙니다
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
		if (!It->CanPlay()) QueryParams.AddIgnoredActor(*It);

	if (OutEnds) OutEnds->Reset();
	if (OutNormals) OutNormals->Reset();
	if (OutHitKinds) OutHitKinds->Reset();
	TMap<AActor*, FShotgunPelletHits> Hits;
	for (const FVector& PelletDirection : MakePelletDirections(Direction))
	{
		const FVector End = Start + PelletDirection * Range;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

		if (OutEnds) OutEnds->Add(bHit ? Hit.ImpactPoint : End);
		if (OutNormals) OutNormals->Add(bHit ? Hit.ImpactNormal : FVector::ZeroVector);
		if (OutHitKinds)
		{
			EPelletHit Kind = bHit ? EPelletHit::Surface : EPelletHit::Nothing;
			if (const AMonsterBase* Monster = Cast<AMonsterBase>(Hit.GetActor()))
				Kind = Monster->ReactsToShots() ? EPelletHit::HurtMonster : EPelletHit::ImmuneMonster;
			OutHitKinds->Add(static_cast<uint8>(Kind));
		}

		if (bHit && Hit.GetActor())
		{
			FShotgunPelletHits& ActorHits = Hits.FindOrAdd(Hit.GetActor());
			if (ActorHits.Count == 0)
			{
				ActorHits.FirstHit = Hit;
			}
			++ActorHits.Count;
		}
	}
	return Hits;
}

float AShotgunItem::GetReloadProgress() const
{
	if (ReloadStartTime < 0.0) return -1.0f;
	const AGameStateBase* State = GetWorld()->GetGameState();
	const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Clamp(static_cast<float>((Now - ReloadStartTime) / ReloadDuration), 0.0f, 1.0f);
}

void AShotgunItem::Reload()
{
	const UInventoryComponent* Inventory = Holder->FindComponentByClass<UInventoryComponent>();
	if (!Inventory || ReloadStartTime >= 0.0 || LoadedShells >= MaxLoadedShells || Inventory->GetReserveShells() <= 0) return;

	// 꺾고 넣고 닫는 동작이 끝난 뒤에 탄이 들어갑니다. 그동안은 쏠 수 없습니다.
	// 들어 있던 탄은 모두 튀어나오고 약실 수만큼 새로 넣습니다. 쏘지 않은 탄은 예비탄으로 돌아갑니다.
	EjectedShells = LoadedShells;
	ReloadingShells = FMath::Min(MaxLoadedShells, Inventory->GetReserveShells() + LoadedShells);
	const AGameStateBase* State = GetWorld()->GetGameState();
	ReloadStartTime = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &AShotgunItem::FinishReload, ReloadDuration, false);
	// 총열을 닫는 소리가 탄이 들어가는 순간보다 살짝 먼저 납니다.
	GetWorldTimerManager().SetTimer(ReloadSoundTimer, this, &AShotgunItem::PlayReloadSound,
		FMath::Max(ReloadDuration - ReloadSoundLeadTime, KINDA_SMALL_NUMBER), false);
	ForceNetUpdate();
}

void AShotgunItem::PlayReloadSound()
{
	PlayItemSound(ReloadSound);
}

void AShotgunItem::FinishReload()
{
	UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (Inventory) Inventory->AddReserveShells(LoadedShells);
	const int32 Taken = Inventory ? Inventory->TakeReserveShells(MaxLoadedShells) : 0;
	LoadedShells = Taken;
	ReloadStartTime = -1.0;
	ReloadingShells = 0;
	EjectedShells = 0;
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Shotgun][Server] %s reloaded %d / loaded: %d / reserve: %d"),
		*GetNameSafe(Holder), Taken, LoadedShells, Inventory ? Inventory->GetReserveShells() : 0);
}

void AShotgunItem::CancelReload()
{
	if (ReloadStartTime < 0.0) return;
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	GetWorldTimerManager().ClearTimer(ReloadSoundTimer);
	ReloadStartTime = -1.0;
	ReloadingShells = 0;
	EjectedShells = 0;
	ForceNetUpdate();
}

void AShotgunItem::OnShockChanged()
{
	if (HasAuthority() && IsShorted()) CancelReload();
}

void AShotgunItem::ApplyHeldState()
{
	Super::ApplyHeldState();

	// 바닥 메시처럼 손에 든 동안은 캐릭터의 표시용 메시가 총열을 그립니다.
	BarrelMesh->SetVisibility(Holder == nullptr, false);
	if (HasAuthority() && !bEquipped) CancelReload();
}

void AShotgunItem::MulticastShotEffects_Implementation(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<FVector_NetQuantizeNormal>& Normals, const TArray<uint8>& HitKinds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 쏜 사람의 손에 든 총이 모든 화면에서 반동으로 튑니다.
	ADimhallowCharacter* Shooter = Cast<ADimhallowCharacter>(Holder);
	if (Shooter) Shooter->PlayHeldRecoil();

	// 판정은 눈에서 했지만 보이는 불꽃과 궤적은 이 화면에 그려진 총의 총구에서 나갑니다.
	FVector Muzzle = Start;
	FRotator MuzzleRotation = Ends.Num() > 0 ? (Ends[0] - Start).Rotation() : GetActorRotation();
	if (Shooter)
	{
		const FTransform MuzzleTransform = Shooter->GetHeldPartViewTransform(FTransform(MuzzleOffset));
		Muzzle = MuzzleTransform.GetLocation();
		MuzzleRotation = MuzzleTransform.Rotator();
	}
	if (MuzzleFlashEffect)
	{
		// 불꽃은 이 화면에 그려진 총열에 붙여서 총과 함께 그립니다. 쏜 사람 화면에서는 1인칭 총처럼 1인칭으로 그립니다.
		bool bFirstPerson = false;
		USceneComponent* Part = Shooter ? Shooter->GetViewedHeldPart(bFirstPerson) : nullptr;
		UNiagaraComponent* Flash = Part
			? UNiagaraFunctionLibrary::SpawnSystemAttached(MuzzleFlashEffect, Part, NAME_None, MuzzleOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true, false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, MuzzleFlashEffect, Muzzle, MuzzleRotation, FVector::OneVector, true, false);
		if (Flash)
		{
			if (bFirstPerson) Flash->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
			Flash->SetVariableFloat(TEXT("User.Global Scale"), MuzzleFlashScale);
			// 빈 탄피는 장전할 때 직접 튀어나오므로 이펙트의 탄피는 끕니다.
			Flash->SetVariableBool(TEXT("User.Use Bullet Shell"), false);
			Flash->Activate(true);
		}
	}
	FlashMuzzleLight(Muzzle);

	for (int32 Index = 0; Index < Ends.Num(); ++Index)
	{
		// 산탄 몇 개만 궤적을 그립니다. 방향이 고르게 섞여 있어서 앞에서부터 골라도 원뿔 전체에 퍼집니다.
		if (TracerEffect && Index < TracerCount)
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AShotgunTracer* Tracer = GetWorld()->SpawnActor<AShotgunTracer>(Muzzle, FRotator::ZeroRotator, Spawn))
				Tracer->Launch(TracerEffect, Muzzle, Ends[Index], TracerSpeed);
		}
		const FVector Normal = Normals.IsValidIndex(Index) ? FVector(Normals[Index]) : FVector::ZeroVector;
		const EPelletHit Kind = HitKinds.IsValidIndex(Index) ? static_cast<EPelletHit>(HitKinds[Index]) : EPelletHit::Nothing;
		// 총이 통하는 괴물은 피가 튀고, 면역인 괴물은 불꽃만 튀어서 소용없다는 걸 알 수 있습니다.
		UNiagaraSystem* Effect = Kind == EPelletHit::Surface ? ImpactEffect.Get()
			: Kind == EPelletHit::HurtMonster ? MonsterHitEffect.Get()
			: Kind == EPelletHit::ImmuneMonster ? ImmuneHitEffect.Get() : nullptr;
		if (Effect)
		{
			if (UNiagaraComponent* Impact = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, Ends[Index], Normal.Rotation(),
				FVector(Kind == EPelletHit::Surface ? ImpactScale : MonsterHitScale)))
			{
				Impact->SetVariableVec3(TEXT("User.Hit Normal"), Normal);
				Impact->SetVariableVec3(TEXT("User.Hit Direction"), (Ends[Index] - Start).GetSafeNormal());
				if (Kind == EPelletHit::HurtMonster) Impact->SetVariableLinearColor(TEXT("User.Base Color"), MonsterHitColor);
			}
		}
	}

	if (FireSound)
	{
		// The sound stays at the firing position even if the shooter moves or drops the gun.
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(FireSoundRadius);
		UGameplayStatics::SpawnSoundAtLocation(this, FireSound, Start, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
	}
}

void AShotgunItem::FlashMuzzleLight(const FVector& Location)
{
	if (MuzzleLightIntensity <= 0.0f) return;
	// 화면에만 보이는 빛입니다. 괴물이 감지하는 광원(LightSourceComponent)이 아닙니다.
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(MuzzleLightIntensity);
	Light->SetLightColor(MuzzleLightColor);
	Light->SetAttenuationRadius(MuzzleLightRadius);
	Light->SetCastShadows(false);
	Light->RegisterComponent();
	Light->SetWorldLocation(Location);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Light, [Light]() { Light->DestroyComponent(); }), MuzzleLightDuration, false);
}
