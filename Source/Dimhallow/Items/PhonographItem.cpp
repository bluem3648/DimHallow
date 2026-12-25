#include "Items/PhonographItem.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Dimhallow.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

APhonographItem::APhonographItem()
{
	// 참나무 상자와 황동 나팔. 바닥에서 물리로 움직일 때의 무게
	ItemMassKg = 14.0f;
	InteractionText = NSLOCTEXT("Item", "PickupPhonograph", "축음기 들기");
	DisplayName = NSLOCTEXT("Item", "Phonograph", "축음기");
	bMetal = false;
	// 배터리처럼 두 팔로 안고, 걷는 속도보다 조금 느리게 움직입니다
	bHeldWithBothHands = true;
	bHeavyCarry = true;
	CarryMoveSpeed = 220.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Body(TEXT("/Game/Items/Meshes/Phonograph/SM_Item_Phonograph.SM_Item_Phonograph"));
	if (Body.Succeeded()) ItemMesh->SetStaticMesh(Body.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Crank(TEXT("/Game/Items/Meshes/Phonograph/SM_Item_Phonograph_Crank.SM_Item_Phonograph_Crank"));
	if (Crank.Succeeded()) CrankMesh->SetStaticMesh(Crank.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Record(TEXT("/Game/Items/Meshes/Phonograph/SM_Item_Phonograph_Record.SM_Item_Phonograph_Record"));
	if (Record.Succeeded()) DrumMesh->SetStaticMesh(Record.Object);
	// 메시의 앞(나팔이 향하는 쪽)은 -Y, 손잡이는 +X 옆면입니다(SourceArt/Items/Phonograph/build_phonograph.py)
	CrankMesh->SetRelativeLocation(FVector(17.5f, 2.0f, 9.0f));
	DrumMesh->SetRelativeLocation(FVector(0.0f, -1.5f, 18.6f));

	static ConstructorHelpers::FObjectFinder<USoundBase> Music(TEXT("/Game/Audio/Items/Phonograph_Loop.Phonograph_Loop"));
	if (Music.Succeeded()) SoundSource->Sound = Music.Object;
	// 굴의 큰 방을 다 덮고 굴 입구까지 희미하게 들리는 거리
	SoundSource->Radius = 1500.0f;
	static ConstructorHelpers::FObjectFinder<USoundBase> Needle(TEXT("/Game/Audio/Items/Phonograph_Needle.Phonograph_Needle"));
	if (Needle.Succeeded()) NeedleSound = Needle.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Audio/Items/Item_LandHeavy.Item_LandHeavy"));
	if (Drop.Succeeded()) DropSound = Drop.Object;
	LandingSound = DropSound;

	// 배터리와 같은 안는 자세. 나팔이 앞을 향하게 90° 돌리고, 화면 아래쪽에 낮게 듭니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(52.0f, 0.0f, -46.0f));
	bFixedInView = true;
	// 내 화면에서는 나팔이 앞을 가리지 않게 몸에 붙여 더 낮추고 조금 왼쪽으로 돌립니다(팔이 닿지 않는 거리면 도로 올라옵니다)
	HeldViewTransform = FTransform(FRotator(0.0f, 80.0f, 0.0f), FVector(44.0f, 2.0f, -50.0f));
	HeldViewMinPitch = -20.0f;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(13.0f, 6.0f, -2.5f);
	SupportHandPoint = FVector(-14.0f, 4.0f, -1.5f);
	bTurnSupportHand = true;
	SupportHandRotation = (FQuat(FMatrix(FVector(0, 0, 1), FVector(0, -1, 0), FVector(1, 0, 0), FVector::ZeroVector)) * FRotator(0.0f, 90.0f, 0.0f).Quaternion()).Rotator();
	HandFingerCurl = 20.0f;
	HandThumbCurl = 25.0f;
	HandFingerJointCurls = { FVector(5.0f, 15.0f, 35.0f), FVector(6.0f, 18.0f, 38.0f), FVector(8.0f, 20.0f, 40.0f), FVector(10.0f, 22.0f, 45.0f) };
	HandFingerSpread = -4.0f;
}

void APhonographItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APhonographItem, bPlayingUntilTaken);
}

void APhonographItem::PlayUntilTaken()
{
	if (!HasAuthority() || Holder) return;
	bPlayingUntilTaken = true;
	SoundSource->SetPlaying(true);
	// 거미가 지나가다 차거나 손으로 끌어 옮겨서 음악째 빼돌리지 못하게 제자리에 고정합니다
	SetFloorPhysicsFrozen(true);
	ScheduleFloorRest();
	ForceNetUpdate();
}

void APhonographItem::OnPickedUp(APawn* NewHolder)
{
	Super::OnPickedUp(NewHolder);
	if (!HasAuthority() || !bPlayingUntilTaken || Holder != NewHolder) return;
	bPlayingUntilTaken = false;
	StopPlaying();
	PlayItemSound(NeedleSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Nest][Server] The phonograph is taken, the music stops"));
	OnTaken.Broadcast(this);
}

void APhonographItem::OnDropped(const FVector& Location, const FRotator& Rotation)
{
	Super::OnDropped(Location, Rotation);
	if (!HasAuthority()) return;
	// 무거워서 내려놓으면 쿵 하고, 근처 소리 괴물이 듣습니다
	PlayItemSound(DropSound);
	MuteLanding(0.8f);
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetActorLocation(), DropNoiseRadius, this);
}

void APhonographItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 오르골과 달리 감는 소리를 괴물도 듣습니다. 거미 곁에서는 감는 것 자체가 도박입니다
	if (!HasAuthority() || !IsWinding() || WindNoiseRadius <= 0.0f) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextWindNoiseTime) return;
	NextWindNoiseTime = Now + WindNoiseInterval;
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetActorLocation(), WindNoiseRadius, Holder);
}

FText APhonographItem::GetSlotLabel() const
{
	return bPlayingUntilTaken ? DisplayName : Super::GetSlotLabel();
}

FQuat APhonographItem::GetMovingPartTurn(int32 PartIndex) const
{
	// 크랭크는 옆면(X축)에서 태엽만큼 돌고, 판은 음악이 나오는 동안 계속 돕니다
	if (PartIndex == 0) return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(GetSpring() * CrankTurnPerWindSecond));
	if (!IsPlaying()) return FQuat::Identity;
	return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(FMath::Fmod(GetServerTime() * RecordTurnSpeed, 360.0)));
}
