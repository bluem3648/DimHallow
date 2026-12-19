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
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Audio/Items/Battery_Drop.Battery_Drop"));
	if (Drop.Succeeded()) DropSound = Drop.Object;

	// 드럼통처럼 몸 앞 아래에 안습니다. 메시는 몸통이 X로 길어서 90° 돌리면 가슴 앞을 가로지르고, 두 손이 앞뒤 다리 묶은 곳 아래를 받칩니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(50.0f, 0.0f, -36.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(24.0f, 4.0f, -12.0f);
	SupportHandPoint = FVector(-24.0f, 3.0f, -12.0f);
	bTurnSupportHand = true;
	SupportHandRotation = (FQuat(FMatrix(FVector(0, 0, 1), FVector(0, -1, 0), FVector(1, 0, 0), FVector::ZeroVector)) * FRotator(0.0f, 90.0f, 0.0f).Quaternion()).Rotator();
	HandFingerCurl = 35.0f;
	HandThumbCurl = 30.0f;
}

void AOfferingItem::OnDropped(const FVector& Location, const FRotator& Rotation)
{
	Super::OnDropped(Location, Rotation);
	if (!HasAuthority()) return;
	// 무거워서 내려놓으면 쿵 하고, 근처 소리 괴물이 듣습니다
	PlayItemSound(DropSound);
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetActorLocation(), DropNoiseRadius, this);
}
