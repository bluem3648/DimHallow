#include "Items/BatteryItem.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ABatteryItem::ABatteryItem()
{
	// 바닥에서 물리로 움직일 때의 무게(큰 배터리)
	ItemMassKg = 4.0f;
	InteractionText = NSLOCTEXT("Item", "PickupBattery", "배터리 들기");
	DisplayName = NSLOCTEXT("Item", "Battery", "배터리");
	bMetal = true;
	bHeldWithBothHands = true;
	// 두 팔로 안고 다닙니다. 걸음은 평소와 같습니다(CarryMoveSpeed 0)
	bHeavyCarry = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/SM_Item_Battery.SM_Item_Battery"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_battery.T_Icon_battery"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Audio/Items/Battery_Drop.Battery_Drop"));
	if (Drop.Succeeded()) DropSound = Drop.Object;
	LandingSound = DropSound;

	// 양손으로 몸 앞 아래쪽에 안아 듭니다. 화면에 고정해 두고, 긴 쪽이 좌우로 놓이게 돌려 두 손이 아래 양쪽 모서리를 받칩니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(46.0f, 0.0f, -24.0f));
	bFixedInView = true;
	HeldViewTransform = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(46.0f, 0.0f, -24.0f));
	// 손바닥을 위로 해서 바닥 양 끝 모서리 밑에 대고, 손가락은 앞으로 뻗어 앞 아래 모서리를 살짝 감습니다. 엄지는 바깥쪽 옆면에 붙입니다.
	// 회전은 측정한 기준 자세(오른손: 손가락 +X, 손바닥 +Z, 검지 쪽 +Y)에서 손가락을 앞(-Y)으로, 검지 쪽을 바깥(+X)으로 돌린 값입니다
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(11.0f, 5.0f, -2.5f);
	// 왼손 기준 자세(손가락 +Y, 손바닥 +X, 검지 쪽 -Z)에서 손가락을 앞(-Y), 손바닥을 위(+Z), 검지 쪽을 바깥(-X)으로 돌립니다.
	// 왼손 뼈는 받침 자리에서 시선 기준 (-2, 1, -1)만큼 비켜 놓이므로 그만큼 미리 뺍니다
	SupportHandPoint = FVector(-12.0f, 3.0f, -1.5f);
	bTurnSupportHand = true;
	SupportHandRotation = (FQuat(FMatrix(FVector(0, 0, 1), FVector(0, -1, 0), FVector(1, 0, 0), FVector::ZeroVector)) * FRotator(0.0f, 90.0f, 0.0f).Quaternion()).Rotator();
	HandFingerCurl = 20.0f;
	HandThumbCurl = 25.0f;
	// 손가락은 거의 펴서 바닥을 받치고, 끝마디만 굽혀 앞 아래 모서리를 감습니다(검지, 중지, 약지, 새끼)
	HandFingerJointCurls = { FVector(5.0f, 15.0f, 35.0f), FVector(6.0f, 18.0f, 38.0f), FVector(8.0f, 20.0f, 40.0f), FVector(10.0f, 22.0f, 45.0f) };
	HandFingerSpread = -4.0f;
}

void ABatteryItem::OnDropped(const FVector& Location, const FRotator& Rotation)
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
