#include "Items/MonsterDropItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMonsterDropItem::AMonsterDropItem()
{
	// 잡기 쉬운 괴물의 값. 자꾸 도망가서 잡기 어려운 괴물의 전리품은 각 생성자에서 더 비싸게 정합니다
	Price = 150;
	// 토템(BP_Item_Valuable_Totem)과 같은 손모양으로 오른손에 쥡니다. 쥐는 자리는 종류마다 메시 아래쪽으로 정합니다
	static ConstructorHelpers::FObjectFinder<USoundBase> Pickup(TEXT("/Game/Audio/Interaction/Item_Pickup.Item_Pickup"));
	if (Pickup.Succeeded()) PickupSound = Pickup.Object;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	HandFingerCurl = 45.0f;
	HandThumbCurl = 0.0f;
}

void AMonsterDropItem::SetUpDrop(const TCHAR* AssetName, const FText& Name)
{
	DisplayName = Name;
	InteractionText = FText::Format(NSLOCTEXT("Item", "PickupMonsterDrop", "{0} 줍기"), Name);
	// 종류마다 경로가 달라서 static으로 캐시하지 않습니다. 생성자에서만 불립니다
	ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(*FString::Printf(TEXT("/Game/Items/Meshes/MonsterDrops/%s/SM_Drop_%s.SM_Drop_%s"), AssetName, AssetName, AssetName));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	const FString IconName = FString(TEXT("T_Icon_")) + FString(AssetName).ToLower();
	ConstructorHelpers::FObjectFinder<UTexture2D> DropIcon(*FString::Printf(TEXT("/Game/UI/SilentFog/%s.%s"), *IconName, *IconName));
	if (DropIcon.Succeeded()) Icon = DropIcon.Object;
}

ALightSeekerEyeItem::ALightSeekerEyeItem()
{
	SetUpDrop(TEXT("LightSeekerEye"), NSLOCTEXT("Item", "LightSeekerEye", "붉은 눈알"));
	// 눈동자가 앞(+X)을 보고 시신경이 뒤로 늘어집니다. 지름 9 cm 눈알 아래를 쥡니다
	HandGripPoint = FVector(0.0f, -1.0f, -4.0f);
}

ALightFearEyeItem::ALightFearEyeItem()
{
	Price = 250;
	SetUpDrop(TEXT("LightFearEye"), NSLOCTEXT("Item", "LightFearEye", "흐린 눈알"));
	HandGripPoint = FVector(0.0f, -1.0f, -3.5f);
}

ASpiderEarItem::ASpiderEarItem()
{
	Price = 200;
	SetUpDrop(TEXT("SpiderEar"), NSLOCTEXT("Item", "SpiderEar", "찢긴 귀"));
	// 바닥에 눕도록 귓바퀴가 위(+Z)를 봅니다. 손에서는 세워서 귓바퀴가 앞을 보게 쥡니다
	HeldOffset = FTransform(FRotator(90.0f, 0.0f, 0.0f), FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(0.0f, -4.5f, -1.5f);
}

AShotFearAntlerItem::AShotFearAntlerItem()
{
	Price = 350;
	SetUpDrop(TEXT("ShotFearAntler"), NSLOCTEXT("Item", "ShotFearAntler", "썩은 뿔"));
	// 61 cm로 길어서 밑동을 쥐고 끝이 앞으로 뻗게 듭니다. 바닥에서는 넓은 면으로 눕습니다
	HeldOffset = FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(52.0f, 20.0f, -14.0f));
	HandGripPoint = FVector(-14.0f, -24.0f, -3.0f);
}

AFaceClingerShardItem::AFaceClingerShardItem()
{
	SetUpDrop(TEXT("FaceClingerShard"), NSLOCTEXT("Item", "FaceClingerShard", "가면 조각"));
	// 바닥에서는 웃는 앞면이 위로 보입니다. 손에서는 세워서 앞면이 든 사람을 봅니다
	HeldOffset = FTransform(FRotator(-90.0f, 0.0f, 0.0f), FVector(32.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(0.0f, -6.0f, 0.0f);
}

AKidnapperHatItem::AKidnapperHatItem()
{
	Price = 300;
	SetUpDrop(TEXT("KidnapperHat"), NSLOCTEXT("Item", "KidnapperHat", "낡은 산타 모자"));
	// 37 cm라 조금 멀리, 털 테두리를 쥡니다
	HeldOffset = FTransform(FVector(45.0f, 20.0f, -14.0f));
	HandGripPoint = FVector(0.0f, -9.0f, -13.0f);
}
