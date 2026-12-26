#include "Items/MonsterDropItem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Net/UnrealNetwork.h"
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
	// 어두운 바닥에서도 떨어진 자리가 보이게 은은한 빛을 냅니다. LightSourceComponent가 아니라서 괴물은 이 빛에 반응하지 않습니다
	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(ItemMesh);
	GlowLight->SetIntensityUnits(ELightUnits::Candelas);
	GlowLight->SetCastShadows(false);
	GlowLight->MaxDrawDistance = 4000.0f;
	GlowLight->MaxDistanceFadeRange = 800.0f;
	GlowLight->SetVisibility(false);
}

void AMonsterDropItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMonsterDropItem, bGlowing);
}

void AMonsterDropItem::OnPickedUp(APawn* NewHolder)
{
	SetGlowing(false);
	Super::OnPickedUp(NewHolder);
}

void AMonsterDropItem::SetGrabbedBy(APawn* Grabber)
{
	if (Grabber) SetGlowing(false);
	Super::SetGrabbedBy(Grabber);
}

void AMonsterDropItem::SetGlowing(bool bNewGlowing)
{
	if (!HasAuthority() || bGlowing == bNewGlowing) return;
	bGlowing = bNewGlowing;
	OnRep_Glowing();
	// 바닥에서 네트워크 휴면 중일 수 있으므로 바뀐 값을 보내게 합니다
	FlushNetDormancy();
	ForceNetUpdate();
}

void AMonsterDropItem::OnRep_Glowing()
{
	GlowLight->SetLightColor(GlowColor);
	GlowLight->SetIntensity(GlowIntensity);
	GlowLight->SetAttenuationRadius(GlowRadius);
	GlowLight->SetVisibility(bGlowing && GlowIntensity > 0.0f);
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

void AMonsterDropItem::SetDropSize(float Scale, float MassKg)
{
	// 손에 든 모습도 같은 크기라, 쥐는 자리도 같이 늘립니다
	ItemMesh->SetRelativeScale3D(FVector(Scale));
	HandGripPoint *= Scale;
	// 크기로 어림하면 너무 무거워지므로 무게는 따로 정합니다
	ItemMassKg = MassKg;
}

ALightSeekerEyeItem::ALightSeekerEyeItem()
{
	GlowColor = FLinearColor(1.0f, 0.25f, 0.15f);
	SetUpDrop(TEXT("LightSeekerEye"), NSLOCTEXT("Item", "LightSeekerEye", "붉은 눈알"));
	// 눈동자가 앞(+X)을 보고 시신경이 뒤로 늘어집니다. 지름 9 cm 눈알 아래를 쥡니다
	HandGripPoint = FVector(0.0f, -1.0f, -4.0f);
	SetDropSize(2.2f, 1.5f);
}

ALightFearEyeItem::ALightFearEyeItem()
{
	Price = 250;
	SetUpDrop(TEXT("LightFearEye"), NSLOCTEXT("Item", "LightFearEye", "흐린 눈알"));
	HandGripPoint = FVector(0.0f, -1.0f, -3.5f);
	SetDropSize(2.2f, 1.5f);
}

ASpiderEarItem::ASpiderEarItem()
{
	Price = 200;
	SetUpDrop(TEXT("SpiderEar"), NSLOCTEXT("Item", "SpiderEar", "찢긴 귀"));
	// 바닥에 눕도록 귓바퀴가 위(+Z)를 봅니다. 손에서는 세워서 귓바퀴가 앞을 보게 쥡니다
	HeldOffset = FTransform(FRotator(90.0f, 0.0f, 0.0f), FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(0.0f, -4.5f, -1.5f);
	SetDropSize(2.8f, 1.0f);
}

AShotFearAntlerItem::AShotFearAntlerItem()
{
	Price = 350;
	GlowColor = FLinearColor(0.35f, 1.0f, 0.45f);
	SetUpDrop(TEXT("ShotFearAntler"), NSLOCTEXT("Item", "ShotFearAntler", "썩은 뿔"));
	// 61 cm로 길어서 밑동을 쥐고 끝이 앞으로 뻗게 듭니다. 바닥에서는 넓은 면으로 눕습니다
	HeldOffset = FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(52.0f, 20.0f, -14.0f));
	HandGripPoint = FVector(-14.0f, -24.0f, -3.0f);
	SetDropSize(1.2f, 6.0f);
}

AFaceClingerShardItem::AFaceClingerShardItem()
{
	SetUpDrop(TEXT("FaceClingerShard"), NSLOCTEXT("Item", "FaceClingerShard", "가면 조각"));
	// 바닥에서는 웃는 앞면이 위로 보입니다. 손에서는 세워서 앞면이 든 사람을 봅니다
	HeldOffset = FTransform(FRotator(-90.0f, 0.0f, 0.0f), FVector(32.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(0.0f, -6.0f, 0.0f);
	SetDropSize(2.0f, 1.0f);
}

AKidnapperHatItem::AKidnapperHatItem()
{
	Price = 300;
	SetUpDrop(TEXT("KidnapperHat"), NSLOCTEXT("Item", "KidnapperHat", "낡은 산타 모자"));
	// 37 cm라 조금 멀리, 털 테두리를 쥡니다
	HeldOffset = FTransform(FVector(45.0f, 20.0f, -14.0f));
	HandGripPoint = FVector(0.0f, -9.0f, -13.0f);
	SetDropSize(1.5f, 2.0f);
}
