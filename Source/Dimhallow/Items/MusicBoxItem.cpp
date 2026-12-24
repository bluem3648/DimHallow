#include "Items/MusicBoxItem.h"
#include "Monster/SoundSourceComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMusicBoxItem::AMusicBoxItem()
{
	// 바닥에서 물리로 움직일 때의 무게(오르골)
	ItemMassKg = 2.0f;
	// 바닥에 놓인 오르골의 크랭크·드럼을 돌리고, 서버는 재생이 끝나는 때를 확인합니다.
	PrimaryActorTick.bCanEverTick = true;

	SoundSource = CreateDefaultSubobject<USoundSourceComponent>(TEXT("SoundSource"));
	SoundSource->bCalmsMonsters = true;

	// 블루프린트에서 다른 소리로 바꿀 수 있습니다.
	static ConstructorHelpers::FObjectFinder<USoundBase> MusicBoxSound(TEXT("/Game/Audio/Items/MusicBox_Loop.MusicBox_Loop"));
	if (MusicBoxSound.Succeeded())
	{
		SoundSource->Sound = MusicBoxSound.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultWind(TEXT("/Game/Audio/Items/MusicBox_WindLoop.MusicBox_WindLoop"));
	if (DefaultWind.Succeeded()) WindSound = DefaultWind.Object;

	// 크랭크와 드럼은 각자 회전축이 피벗인 별도 메시입니다. 위치는 상자 메시에서 떼어 낸 자리입니다.
	auto MakePart = [this](const TCHAR* Name, const TCHAR* MeshPath, const FVector& Location)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(ItemMesh);
		Part->SetRelativeLocation(Location);
		// 줍기 판정과 충돌은 상자가 맡습니다.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetReceivesDecals(false);
		ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(MeshPath);
		if (Mesh.Succeeded()) Part->SetStaticMesh(Mesh.Object);
		return Part;
	};
	CrankMesh = MakePart(TEXT("CrankMesh"), TEXT("/Game/Items/Meshes/MusicBox/SM_Item_MusicBox_Crank.SM_Item_MusicBox_Crank"), FVector(1.0994f, -9.0698f, -1.1247f));
	DrumMesh = MakePart(TEXT("DrumMesh"), TEXT("/Game/Items/Meshes/MusicBox/SM_Item_MusicBox_Drum.SM_Item_MusicBox_Drum"), FVector(-0.0616f, -2.4698f, -1.2390f));

	InteractionText = NSLOCTEXT("Item", "PickupMusicBox", "오르골 줍기");
	DisplayName = NSLOCTEXT("Item", "MusicBox", "오르골");
}

void AMusicBoxItem::BeginPlay()
{
	// 블루프린트에서 옮긴 자리까지 돌기 전 기준으로 삼습니다.
	CrankBase = CrankMesh->GetRelativeTransform();
	DrumBase = DrumMesh->GetRelativeTransform();
	Super::BeginPlay();
}

void AMusicBoxItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMusicBoxItem, bWinding);
	DOREPLIFETIME(AMusicBoxItem, bUnwinding);
	DOREPLIFETIME(AMusicBoxItem, WindStartTime);
	DOREPLIFETIME(AMusicBoxItem, WindStartSpring);
	DOREPLIFETIME(AMusicBoxItem, PlayStartTime);
	DOREPLIFETIME(AMusicBoxItem, PlayStartSpring);
}

double AMusicBoxItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

float AMusicBoxItem::GetSpringAt(double Now) const
{
	// 감는 동안은 감은 시간만큼 늘고, 재생하는 동안은 재생 시간에 맞춰 줄어듭니다.
	if (bWinding)
	{
		return FMath::Min(WindStartSpring + static_cast<float>(FMath::Max(Now - WindStartTime, 0.0)), MaxWindTime);
	}
	if (bUnwinding)
	{
		return FMath::Max(PlayStartSpring - static_cast<float>(FMath::Max(Now - PlayStartTime, 0.0)) / GetPlayTimePerWindSecond(), 0.0f);
	}
	return 0.0f;
}

float AMusicBoxItem::GetSpring() const
{
	return GetSpringAt(GetServerTime());
}

bool AMusicBoxItem::IsPlaying() const
{
	return SoundSource->IsPlaying();
}

FQuat AMusicBoxItem::GetMovingPartTurn(int32 PartIndex) const
{
	// 크랭크는 태엽이 감긴 만큼 돌아가 있고, 드럼은 톱니로 이어진 것처럼 크랭크를 따라 천천히 돕니다.
	const float Crank = GetSpring() * CrankTurnPerWindSecond;
	const float Angle = PartIndex == 0 ? Crank : Crank * DrumTurnPerCrankTurn;
	return FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Angle));
}

void AMusicBoxItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 감긴 만큼 다 풀리면 서버가 재생을 끝냅니다.
	if (HasAuthority() && bUnwinding && GetSpring() <= 0.0f) StopPlaying();

	if (CrankMesh->IsVisible()) CrankMesh->SetRelativeTransform(FTransform(GetMovingPartTurn(0)) * CrankBase);
	if (DrumMesh->IsVisible()) DrumMesh->SetRelativeTransform(FTransform(GetMovingPartTurn(1)) * DrumBase);
	UpdateWindAudio();
}

void AMusicBoxItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WindAudio) WindAudio->Stop();
	Super::EndPlay(EndPlayReason);
}

void AMusicBoxItem::UpdateWindAudio()
{
	if (GetNetMode() == NM_DedicatedServer || !WindSound) return;
	// 감는 동안 딸깍 소리를 반복하고, 태엽이 끝까지 감기면 크랭크와 함께 멈춥니다.
	const bool bClicking = IsWinding() && GetSpring() < MaxWindTime;
	if (!bClicking)
	{
		if (WindAudio && WindAudio->IsPlaying()) WindAudio->Stop();
		return;
	}
	if (!WindAudio)
	{
		// 들고 있으면 소유자 카메라에 붙은 이 액터를 따라 들립니다.
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
		WindAudio = UGameplayStatics::SpawnSoundAttached(WindSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, false, WindSoundVolume, 1.0f, 0.0f, Attenuation, nullptr, false);
		return;
	}
	if (!WindAudio->IsPlaying()) WindAudio->Play();
}

FText AMusicBoxItem::GetSlotLabel() const
{
	const FText Seconds = FText::AsNumber(FMath::CeilToInt(GetSpring() * (IsWinding() ? 1.0f : GetPlayTimePerWindSecond())));
	if (IsWinding()) return FText::Format(NSLOCTEXT("Item", "MusicBoxWinding", "{0} (감는 중 {1}초)"), GetLeveledName(), Seconds);
	if (IsPlaying()) return FText::Format(NSLOCTEXT("Item", "MusicBoxPlaying", "{0} (재생 중 {1}초)"), GetLeveledName(), Seconds);
	return GetLeveledName();
}

void AMusicBoxItem::StartUse()
{
	if (IsWinding()) return;
	// 재생 중에 다시 감으면 남은 태엽에 이어서 감습니다. 감는 동안은 소리가 멈춥니다.
	const double Now = GetServerTime();
	WindStartSpring = GetSpringAt(Now);
	WindStartTime = Now;
	bWinding = true;
	bUnwinding = false;
	SoundSource->SetPlaying(false);
	ForceNetUpdate();
}

void AMusicBoxItem::StopUse()
{
	if (!IsWinding()) return;
	// 손을 놓으면 감은 시간의 몇 배 동안 재생합니다. 손에서 내려가거나 바닥에 버려도 끝까지 재생합니다.
	const double Now = GetServerTime();
	const float Spring = GetSpringAt(Now);
	bWinding = false;
	if (Spring > KINDA_SMALL_NUMBER)
	{
		PlayStartSpring = Spring;
		PlayStartTime = Now;
		bUnwinding = true;
		SoundSource->SetPlaying(true);
	}
	ForceNetUpdate();
}

void AMusicBoxItem::StopPlaying()
{
	bUnwinding = false;
	PlayStartSpring = 0.0f;
	SoundSource->SetPlaying(false);
	ForceNetUpdate();
}

void AMusicBoxItem::ApplyHeldState()
{
	Super::ApplyHeldState();

	// 손에 든 동안은 캐릭터의 표시용 메시가 크랭크와 드럼을 그립니다.
	CrankMesh->SetVisibility(Holder == nullptr, false);
	DrumMesh->SetVisibility(Holder == nullptr, false);
}
