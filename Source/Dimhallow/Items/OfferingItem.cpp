#include "Items/OfferingItem.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AOfferingItem::AOfferingItem()
{
	// 묶은 사슴 한 마리. 바닥에서 물리로 움직일 때의 무게
	ItemMassKg = 40.0f;
	InteractionText = NSLOCTEXT("Item", "PickupOffering", "재물 들기");
	DisplayName = NSLOCTEXT("Item", "Offering", "재물 (묶인 짐승)");
	bHeldWithBothHands = true;
	// 배터리처럼 두 팔로 안고, 걸음보다 느리게만 움직입니다
	bHeavyCarry = true;
	CarryMoveSpeed = 160.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Offering/SM_Item_Offering.SM_Item_Offering"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Audio/Items/Offering_Drop.Offering_Drop"));
	if (Drop.Succeeded()) DropSound = Drop.Object;
	LandingSound = DropSound;

	// 드럼통처럼 몸 앞 아래에 안습니다. 메시는 몸통이 X로 길어서 90° 돌리면 가슴 앞을 가로지르고, 묶은 다리(-Y)는 앞으로 나갑니다.
	// 등 쪽(+Y 15)이 눈에서 40cm 앞에 오게 해서 가슴에 박혀 보이지 않게 합니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(55.0f, 0.0f, -32.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	// 크고 낮게 안으므로 발밑을 내려다봐도 따라 내려가지 않습니다
	HeldViewMinPitch = -20.0f;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(24.0f, 2.0f, -13.0f);
	SupportHandPoint = FVector(-24.0f, 2.0f, -13.0f);
	bTurnSupportHand = true;
	SupportHandRotation = (FQuat(FMatrix(FVector(0, 0, 1), FVector(0, -1, 0), FVector(1, 0, 0), FVector::ZeroVector)) * FRotator(0.0f, 90.0f, 0.0f).Quaternion()).Rotator();
	HandFingerCurl = 35.0f;
	HandThumbCurl = 30.0f;

	// 들면 왼쪽 어깨에 걸쳐 멥니다. 몸통이 앞뒤로 눕고 묶은 다리가 바깥을 향합니다(블렌더 어깨 메기 미리보기에서 잰 자리). View가 붙은 값은 드는 사람 화면에서만 쓰는 자리
	bShoulderCarry = true;
	ShoulderCarryOffset = FVector(-4.0f, -8.0f, 3.0f);
	ShoulderCarryRotation = FRotator(12.0f, 180.0f, 0.0f);
	ShoulderCarryViewOffset = FVector(28.0f, -56.0f, -6.0f);
	ShoulderCarryViewRotation = FRotator(5.0f, 184.0f, 0.0f);
}

void AOfferingItem::OnDropped(const FVector& Location, const FRotator& Rotation)
{
	Super::OnDropped(Location, Rotation);
	if (!HasAuthority()) return;
	// 무거워서 내려놓으면 쿵 하고, 근처 소리 괴물이 듣습니다
	PlayItemSound(DropSound);
	// 놓을 때 이미 소리가 났으므로 바로 바닥에 닿는 소리는 겹치지 않게 합니다
	MuteLanding(0.8f);
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetActorLocation(), DropNoiseRadius, this);
}
