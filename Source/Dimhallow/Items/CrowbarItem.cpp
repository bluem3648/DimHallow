#include "Items/CrowbarItem.h"
#include "Animation/AnimSequenceBase.h"
#include "DimhallowCharacter.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Inventory/InventoryComponent.h"
#include "FearComponent.h"
#include "Monster/MonsterBase.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

ACrowbarItem::ACrowbarItem()
{
	// 바닥에서 물리로 움직일 때의 무게(쇠지렛대)
	ItemMassKg = 2.5f;
	InteractionText = NSLOCTEXT("Item", "PickupCrowbar", "쇠지렛대 줍기");
	DisplayName = NSLOCTEXT("Item", "Crowbar", "쇠지렛대");
	bMetal = true;

	// 육각 쇠막대. 자루가 Z축이고 피벗이 손으로 쥐는 자리, 갈고리는 위쪽에서 앞(+X)으로 굽습니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Crowbar/SM_Item_Crowbar.SM_Item_Crowbar"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_crowbar.T_Icon_crowbar"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Audio/Items/Crowbar_Swing.Crowbar_Swing"));
	if (Swing.Succeeded()) SwingSound = Swing.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Hit(TEXT("/Game/Audio/Items/Crowbar_Hit.Crowbar_Hit"));
	if (Hit.Succeeded()) HitSound = Hit.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> HitHard(TEXT("/Game/Audio/Items/Crowbar_HitHard.Crowbar_HitHard"));
	if (HitHard.Succeeded()) HitHardSound = HitHard.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> HitMetal(TEXT("/Game/Audio/Items/Crowbar_HitMetal.Crowbar_HitMetal"));
	if (HitMetal.Succeeded()) HitMetalSound = HitMetal.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> HitCorpse(TEXT("/Game/Audio/Items/Crowbar_HitCorpse.Crowbar_HitCorpse"));
	if (HitCorpse.Succeeded()) HitCorpseSound = HitCorpse.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Dust(TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Concrete.NS_Impact_Concrete"));
	if (Dust.Succeeded()) HitHardEffect = Dust.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> SwingMotion(TEXT("/Game/Characters/Player/Anims/A_Player_CrowbarSwing.A_Player_CrowbarSwing"));
	if (SwingMotion.Succeeded()) SwingAnimation = SwingMotion.Object;

	// 막대 축이 주먹 구멍 가운데를 손가락 마디 줄과 나란히 지나도록 맞춘 값입니다(손가락 뼈 위치로 계산). 갈고리 끝은 앞을 향합니다
	bFixedInView = false;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(3.12f, -3.04f, -2.14f);
	HandGripRotation = FRotator(-9.02f, -1.49f, 3.89f);
	HandShift = FVector(-18.0f, 12.0f, -30.0f);
	HandFingerCurl = 70.0f;
	// 지름 2.6 cm 쇠막대를 감싸 쥡니다. 손가락 마디가 막대 축에서 2.4 cm쯤 떨어지게 굽히고, 새끼손가락 쪽일수록 조금 더 굽습니다
	HandFingerJointCurls = { FVector(44.0f, 78.0f, 54.0f), FVector(46.0f, 80.0f, 56.0f), FVector(49.0f, 82.0f, 58.0f), FVector(52.0f, 84.0f, 60.0f) };
	ThirdPersonGripShift = FVector::ZeroVector;
	// 1인칭 화면에서는 손을 화면 밖 오른쪽 아래로 내려, 막대가 화면 오른쪽 아래에서 세워져 올라오고 갈고리 끝이 앞을 보게 합니다
	FirstPersonHandShift = FVector(10.0f, -8.0f, -10.0f);
	HandThumbCurl = 35.0f;
}

void ACrowbarItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACrowbarItem, SwingStartTime);
	DOREPLIFETIME(ACrowbarItem, BlowsUsed);
}

double ACrowbarItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float ACrowbarItem::GetSwingProgress() const
{
	if (SwingStartTime < 0.0) return -1.0f;
	const float Progress = static_cast<float>((GetServerTime() - SwingStartTime) / SwingDuration);
	return Progress >= 0.0f && Progress < 1.0f ? Progress : -1.0f;
}

bool ACrowbarItem::GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const
{
	return GetSwingMotion(WindUpShift, WindUpTilt, StrikeShift, StrikeTilt, OutShift, OutTilt);
}

bool ACrowbarItem::GetThirdPersonUseHandMotion(FVector& OutShift, FRotator& OutTilt) const
{
	// 동료 화면의 휘두르기는 상체 모션이 맡습니다
	if (SwingAnimation) return false;
	return GetSwingMotion(ThirdPersonWindUpShift, ThirdPersonWindUpTilt, ThirdPersonStrikeShift, ThirdPersonStrikeTilt, OutShift, OutTilt);
}

bool ACrowbarItem::GetUseBodyAnimation(UAnimSequenceBase*& OutAnimation, float& OutTime, float& OutAlpha) const
{
	const float Progress = GetSwingProgress();
	if (Progress < 0.0f || !SwingAnimation) return false;
	// 모션을 빠르게 돌려, 쇠지렛대가 내려오는 순간이 맞았는지 판정하는 때와 겹치게 합니다
	const float Hit = FMath::Clamp(HitDelay / FMath::Max(SwingDuration, 0.01f), 0.05f, 0.95f);
	OutTime = Progress < Hit ? FMath::Lerp(SwingAnimationStart, SwingAnimationImpact, Progress / Hit)
		: FMath::Lerp(SwingAnimationImpact, SwingAnimationEnd, (Progress - Hit) / (1.0f - Hit));
	const float In = FMath::Clamp(Progress / SwingAnimationBlendIn, 0.0f, 1.0f);
	const float Out = FMath::Clamp((1.0f - Progress) / SwingAnimationBlendOut, 0.0f, 1.0f);
	OutAlpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(In, Out));
	OutAnimation = SwingAnimation;
	return true;
}

bool ACrowbarItem::GetSwingMotion(const FVector& UpShift, const FRotator& UpTilt, const FVector& DownShift, const FRotator& DownTilt, FVector& OutShift, FRotator& OutTilt) const
{
	const float Progress = GetSwingProgress();
	if (Progress < 0.0f) return false;

	// 뒤로 젖혔다가(빠르게) 몸 앞을 가로질러 내려치고(더 빠르게) 천천히 제자리로 돌아옵니다
	const float Up = FMath::Clamp(WindUpShare, 0.05f, 0.9f);
	const float Down = FMath::Clamp(StrikeShare, Up + 0.05f, 0.95f);
	FVector Shift;
	FQuat Tilt;
	if (Progress < Up)
	{
		const float A = FMath::InterpEaseOut(0.0f, 1.0f, Progress / Up, 2.0f);
		Shift = UpShift * A;
		Tilt = FQuat::Slerp(FQuat::Identity, UpTilt.Quaternion(), A);
	}
	else if (Progress < Down)
	{
		const float A = FMath::InterpEaseIn(0.0f, 1.0f, (Progress - Up) / (Down - Up), 2.0f);
		Shift = FMath::Lerp(UpShift, DownShift, A);
		Tilt = FQuat::Slerp(UpTilt.Quaternion(), DownTilt.Quaternion(), A);
	}
	else
	{
		const float A = FMath::SmoothStep(0.0f, 1.0f, (Progress - Down) / (1.0f - Down));
		Shift = FMath::Lerp(DownShift, FVector::ZeroVector, A);
		Tilt = FQuat::Slerp(DownTilt.Quaternion(), FQuat::Identity, A);
	}
	OutShift = Shift;
	OutTilt = Tilt.Rotator();
	return true;
}

void ACrowbarItem::StartUse()
{
	if (!HasAuthority() || !IsValid(Holder)) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastSwingTime < SwingInterval) return;
	LastSwingTime = Now;
	SwingStartTime = GetServerTime();
	ForceNetUpdate();

	// 휘두르는 소리는 사람만 듣습니다. 괴물에게 알리지 않습니다(SoundSourceSubsystem에 보고하지 않음)
	PlayItemSound(SwingSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s swings"), *GetNameSafe(Holder));
	GetWorld()->GetTimerManager().SetTimer(HitTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { LandBlow(); }), FMath::Max(HitDelay, KINDA_SMALL_NUMBER), false);
}

AActor* ACrowbarItem::LandBlow()
{
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	// 휘두르는 사이에 내려놓았거나 쓰러졌으면 헛방입니다
	if (!HasAuthority() || !IsValid(Player) || !IsEquipped() || !Player->CanPlay()) return nullptr;

	// 서버가 아는 소유자의 눈과 조준 방향으로 판정합니다
	const FVector Start = Player->GetPawnViewLocation();
	const FVector Direction = Player->GetBaseAimRotation().Vector();
	const FVector End = Start + Direction * Reach;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CrowbarBlow), false, Player);
	// 맞은 곳의 재질에 따라 소리를 고릅니다
	Query.bReturnPhysicalMaterial = true;
	Query.AddIgnoredActor(this);
	TArray<AActor*> Attached;
	Player->GetAttachedActors(Attached, true, true);
	Query.AddIgnoredActors(Attached);

	// 사람과 괴물: 몸통(캡슐)이 Visibility에 안 맞으므로 Pawn 타입으로 굵게 훑어 가장 가까운 쪽을 맞힙니다
	TArray<FHitResult> PawnHits;
	GetWorld()->SweepMultiByObjectType(PawnHits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(HitRadius), Query);
	// 벽: 막대 끝이 닿는 단단한 것. 벽 너머의 괴물은 맞지 않습니다
	FHitResult Wall;
	const bool bWall = GetWorld()->SweepSingleByChannel(Wall, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HitRadius * 0.3f), Query);

	AActor* Target = nullptr;
	FHitResult TargetHit;
	for (const FHitResult& Hit : PawnHits)
	{
		AActor* Other = Hit.GetActor();
		if (!Other || Other == Player) continue;
		if (bWall && Wall.Distance + 1.0f < Hit.Distance && Wall.GetActor() != Other) break;
		if (const AMonsterBase* Monster = Cast<AMonsterBase>(Other)) { if (Monster->IsDead()) continue; }
		else if (const ADimhallowCharacter* Mate = Cast<ADimhallowCharacter>(Other)) { if (!Mate->CanPlay()) continue; }
		else continue;
		Target = Other;
		TargetHit = Hit;
		break;
	}

	if (AMonsterBase* Monster = Cast<AMonsterBase>(Target))
	{
		// 데미지로 처형이 풀리고(붙잡힌 사람은 체력을 잃고 풀려남) 잠깐 멈칫합니다. 그 뒤 길게 기절시킵니다
		const float Damage = ForUpgrade(UpgradeDamage);
		UGameplayStatics::ApplyPointDamage(Monster, Damage, Direction, TargetHit, Player->GetController(), this, UDamageType::StaticClass());
		const bool bStunned = Monster->TryLongStun(StunDuration);
		PlayItemSound(HitSound);
		UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s hit %s: %.0f damage, stunned %d"), *GetNameSafe(Player), *Monster->GetName(), Damage, bStunned);
		CountBlow();
	}
	else if (Target)
	{
		UGameplayStatics::ApplyPointDamage(Target, PlayerDamage, Direction, TargetHit, Player->GetController(), this, UDamageType::StaticClass());
		// 쇠지렛대로 맞은 동료는 정신이 번쩍 들어 공포심이 줄어듭니다
		if (const ADimhallowCharacter* Mate = Cast<ADimhallowCharacter>(Target))
			if (UFearComponent* Fear = Mate->GetFear()) Fear->ChangeFear(-PlayerFearRelief, TEXT("hit by a teammate's crowbar"));
		PlayItemSound(HitSound);
		UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s hit %s: %.0f damage"), *GetNameSafe(Player), *Target->GetName(), PlayerDamage);
		CountBlow();
	}
	else if (bWall)
	{
		MulticastHitHard(Wall.ImpactPoint, Wall.ImpactNormal, ClassifySurface(Wall));
		UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s struck %s (surface %d, %s)"), *GetNameSafe(Player), *GetNameSafe(Wall.GetActor()), ClassifySurface(Wall), *GetNameSafe(Wall.GetComponent() ? Wall.GetComponent()->GetMaterial(0) : nullptr));
	}
	else
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s swung at nothing"), *GetNameSafe(Player));
	}
	return Target;
}

uint8 ACrowbarItem::ClassifySurface(const FHitResult& Hit) const
{
	// 죽은 괴물의 몸
	if (const AMonsterBase* Monster = Cast<AMonsterBase>(Hit.GetActor()); Monster && Monster->IsDead()) return 2;
	// 금속: 발소리와 같은 Physical Surface 이름(Metal), 없으면 물리 재질 이름으로 봅니다
	const UPhysicalMaterial* Physical = Hit.PhysMaterial.Get();
	if (Physical && Physical->SurfaceType != SurfaceType_Default)
		for (const FPhysicalSurfaceName& Named : UPhysicsSettings::Get()->PhysicalSurfaces)
			if (Named.Type == Physical->SurfaceType) return Named.Name.ToString().Contains(TEXT("Metal")) ? 1 : 0;
	// 재질이 지정되지 않았으면 맞은 곳의 머티리얼·메시 이름으로 봅니다(발소리와 같은 방식)
	auto IsMetal = [this](const FString& Name) { for (const FString& Word : MetalKeywords) if (!Word.IsEmpty() && Name.Contains(Word)) return true; return false; };
	if (const UPrimitiveComponent* Component = Hit.GetComponent())
	{
		int32 Section = 0;
		const UMaterialInterface* Material = Hit.FaceIndex != INDEX_NONE ? Component->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
		if (!Material) Material = Component->GetMaterial(0);
		if (Material && IsMetal(Material->GetName())) return 1;
		if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component); Mesh && Mesh->GetStaticMesh() && IsMetal(Mesh->GetStaticMesh()->GetName())) return 1;
	}
	if (Physical && Physical != GEngine->DefaultPhysMaterial && IsMetal(Physical->GetName())) return 1;
	// 발전기·배터리 상자처럼 코드로 만든 쇠 물건은 액터 종류 이름으로 봅니다
	if (const AActor* Actor = Hit.GetActor(); Actor && IsMetal(Actor->GetClass()->GetName())) return 1;
	return 0;
}

void ACrowbarItem::MulticastHitHard_Implementation(FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal, uint8 Surface)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 금속은 쇳소리, 죽은 몸은 질척한 소리, 그 밖의 흙·돌·나무·재질 없는 곳은 탁 소리입니다
	USoundBase* Sound = Surface == 1 && HitMetalSound ? HitMetalSound.Get() : Surface == 2 && HitCorpseSound ? HitCorpseSound.Get() : HitHardSound.Get();
	if (Sound)
	{
		// 사람만 듣는 소리라 괴물에게 알리지 않습니다. 아이템 소리와 같은 거리까지 들립니다
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, 1.0f, FMath::FRandRange(0.92f, 1.08f), 0.0f, Attenuation);
	}
	// 죽은 몸에는 먼지가 일지 않습니다
	if (HitHardEffect && Surface != 2) UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitHardEffect, Location, Normal.Rotation(), FVector(0.4f));
}

void ACrowbarItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(HitTimer);
	Super::EndPlay(EndPlayReason);
}

int32 ACrowbarItem::GetMaxBlows() const
{
	return UpgradeBlows.IsEmpty() ? 0 : UpgradeBlows[FMath::Clamp(GetUpgradeLevel() - 1, 0, UpgradeBlows.Num() - 1)];
}

int32 ACrowbarItem::GetBlowsLeft() const
{
	const int32 Max = GetMaxBlows();
	return Max > 0 ? FMath::Max(Max - BlowsUsed, 0) : -1;
}

void ACrowbarItem::SetBlowsUsed(int32 Used)
{
	if (!HasAuthority()) return;
	BlowsUsed = FMath::Max(Used, 0);
	ForceNetUpdate();
}

FText ACrowbarItem::GetSlotLabel() const
{
	// 남은 횟수 / 이 단계의 최대 횟수. 부서지지 않으면 이름을 그대로 둡니다
	const int32 Left = GetBlowsLeft();
	return Left >= 0 ? FText::FromString(FString::Printf(TEXT("%d / %d"), Left, GetMaxBlows())) : Super::GetSlotLabel();
}

void ACrowbarItem::CountBlow()
{
	if (!HasAuthority() || GetMaxBlows() <= 0) return;
	++BlowsUsed;
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s blows left %d / %d"), *GetName(), GetBlowsLeft(), GetMaxBlows());
	if (GetBlowsLeft() == 0) GetWorldTimerManager().SetTimer(BreakTimer, this, &ACrowbarItem::BreakApart, FMath::Max(BreakDelay, 0.01f), false);
}

void ACrowbarItem::BreakApart()
{
	if (!HasAuthority()) return;
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	UE_LOG(LogDimhallow, Log, TEXT("[Crowbar][Server] %s broke in %s's hands"), *GetName(), *GetNameSafe(Player));
	// 다 닳은 쇠지렛대는 부딪히는 소리를 내며 손에서 사라집니다
	MulticastHitHard(GetActorLocation(), FVector::UpVector, 1);
	if (UInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr) Inventory->RemoveItem(this);
	Destroy();
}
