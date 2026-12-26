#include "Items/WasteItem.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWasteItem::AWasteItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupWaste", "폐기물 들기");
	DisplayName = NSLOCTEXT("Item", "Waste", "폐기물");
}

ASmallWasteItem::ASmallWasteItem()
{
	// 묶은 자루 하나. 바닥에서 구를 때의 무게
	ItemMassKg = 5.0f;
	InteractionText = NSLOCTEXT("Item", "PickupSmallWaste", "폐기물 자루 들기");
	DisplayName = NSLOCTEXT("Item", "SmallWaste", "폐기물 자루");
	bHeavyWaste = false;
	static ConstructorHelpers::FObjectFinder<USoundBase> Sack(TEXT("/Game/Audio/Items/Waste_SackDrop.Waste_SackDrop"));
	if (Sack.Succeeded()) LandingSound = Sack.Object;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Waste/SM_Item_WasteSack.SM_Item_WasteSack"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);

	// 오른손에 받쳐 화면 오른쪽 아래에 듭니다
	HeldOffset = FTransform(FRotator::ZeroRotator, FVector(55.0f, 22.0f, -26.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	HandFingerCurl = 55.0f;
	HandThumbCurl = 30.0f;
}

AHeavyWasteItem::AHeavyWasteItem()
{
	// 봉인한 드럼통. 바닥에서 물리로 움직일 때의 무게
	ItemMassKg = 30.0f;
	InteractionText = NSLOCTEXT("Item", "PickupHeavyWaste", "폐기물 드럼통 들기");
	DisplayName = NSLOCTEXT("Item", "HeavyWaste", "폐기물 드럼통");
	bHeavyWaste = true;
	bMetal = true;
	bHeldWithBothHands = true;
	// 배터리처럼 두 팔로 안고, 걸음보다 느리게만 움직입니다
	bHeavyCarry = true;
	CarryMoveSpeed = 170.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Waste/SM_Item_WasteDrum.SM_Item_WasteDrum"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Audio/Items/Battery_Drop.Battery_Drop"));
	if (Drop.Succeeded()) DropSound = Drop.Object;
	LandingSound = DropSound;

	// 배터리와 같은 자세로 몸 앞 아래에 안습니다(배터리처럼 90° 돌려 두 손이 통의 좌우 옆면 아래를 받칩니다). 통이 커서 조금 더 앞, 더 아래에 둡니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(52.0f, 0.0f, -38.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	// 낮게 안으므로 발밑을 내려다봐도 따라 내려가지 않습니다(따라가면 가슴으로 들어옵니다)
	HeldViewMinPitch = -25.0f;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(17.0f, 5.0f, -14.0f);
	SupportHandPoint = FVector(-17.0f, 3.0f, -13.0f);
	bTurnSupportHand = true;
	SupportHandRotation = (FQuat(FMatrix(FVector(0, 0, 1), FVector(0, -1, 0), FVector(1, 0, 0), FVector::ZeroVector)) * FRotator(0.0f, 90.0f, 0.0f).Quaternion()).Rotator();
	HandFingerCurl = 25.0f;
	HandThumbCurl = 25.0f;

	// 들면 왼쪽 어깨에 눕혀 멥니다. 통의 축(Z)이 앞을 향하고, 반지름(19.5cm)만큼 어깨 위로 올라갑니다. View가 붙은 값은 드는 사람 화면에서만 쓰는 자리
	bShoulderCarry = true;
	ShoulderCarryOffset = FVector(0.0f, -8.0f, 20.0f);
	ShoulderCarryRotation = FRotator(90.0f, 0.0f, 0.0f);
	ShoulderCarryViewOffset = FVector(31.0f, -43.0f, -4.0f);
	ShoulderCarryViewRotation = FRotator(90.0f, 0.0f, 0.0f);
}

void AHeavyWasteItem::OnDropped(const FVector& Location, const FRotator& Rotation)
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
