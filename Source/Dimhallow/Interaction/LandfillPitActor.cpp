#include "Interaction/LandfillPitActor.h"
#include "Items/WasteItem.h"
#include "Match/SubMission.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Dimhallow.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ALandfillPitActor::ALandfillPitActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// 정적 레벨 액터라 모든 컴퓨터에 있습니다. 묻는 판단은 서버만 하고, 소리만 모두에게 보냅니다

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 구덩이 바닥부터 흙둑 높이까지. 모양만 쓰고 충돌은 없습니다(에디터에서만 보임)
	DumpZone = CreateDefaultSubobject<UBoxComponent>(TEXT("DumpZone"));
	DumpZone->SetupAttachment(Root);
	DumpZone->SetBoxExtent(FVector(700.0f, 900.0f, 200.0f));
	DumpZone->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	DumpZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DumpZone->SetHiddenInGame(true);
	DumpZone->ShapeColor = FColor(200, 120, 40);

	static ConstructorHelpers::FObjectFinder<USoundBase> Thud(TEXT("/Game/Audio/Interaction/Landfill_Bury.Landfill_Bury"));
	if (Thud.Succeeded()) BurySound = Thud.Object;
}

bool ALandfillPitActor::IsInPit(const FVector& Location) const
{
	const FVector Local = DumpZone->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = DumpZone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool ALandfillPitActor::TryBury(AWasteItem* Waste)
{
	if (!HasAuthority() || !IsValid(Waste) || Waste->GetHolder() || !IsInPit(Waste->GetActorLocation())) return false;
	const FVector Where = Waste->GetActorLocation();
	UE_LOG(LogDimhallow, Log, TEXT("[Landfill][Server] Buried %s"), *Waste->GetClass()->GetName());
	MulticastPlayBury(Where);
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(Where, BuryNoiseRadius, this);
	// 의뢰는 묻힌 폐기물이 작은 것인지 무거운 것인지 보고 셉니다. 센 다음에 없앱니다
	USubMission::Notify(this, SubMissionEvents::WasteDumped, Waste, 1);
	Settling.Remove(Waste);
	Waste->Destroy();
	return true;
}

void ALandfillPitActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) return;
	CheckTimer += DeltaSeconds;
	if (CheckTimer < CheckInterval) return;
	CheckTimer = 0.0f;

	// 폐기물은 몇 개뿐이라 하나씩 봅니다. 구덩이 안에 아무도 들지 않은 채 잠깐 머물면 묻습니다
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<AWasteItem*> ToBury;
	for (TActorIterator<AWasteItem> It(GetWorld()); It; ++It)
	{
		if (It->GetHolder() || !IsInPit(It->GetActorLocation()))
		{
			Settling.Remove(*It);
			continue;
		}
		const float& Since = Settling.FindOrAdd(*It, Now);
		if (Now - Since >= SettleTime) ToBury.Add(*It);
	}
	for (AWasteItem* Waste : ToBury) TryBury(Waste);
}

void ALandfillPitActor::MulticastPlayBury_Implementation(FVector_NetQuantize Location)
{
	if (!BurySound) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(BurySoundRadius);
	UGameplayStatics::PlaySoundAtLocation(this, BurySound, Location, 1.0f, 1.0f, 0.0f, Attenuation);
}
