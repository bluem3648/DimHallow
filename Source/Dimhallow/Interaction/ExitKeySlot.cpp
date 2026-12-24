#include "Interaction/ExitKeySlot.h"
#include "Interaction/ExitGateActor.h"
#include "Items/KeycardItem.h"
#include "Inventory/InventoryComponent.h"
#include "DimhallowCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AExitKeySlot::AExitKeySlot()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	// 카드가 슬롯에 밀려 들어가는 동안만 틱을 켭니다
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	// 액터 원점은 제어함 앞면 위의 슬롯 자리이고, +X가 제어함 밖(사람 쪽)입니다
	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	SetRootComponent(HitBox);
	HitBox->SetBoxExtent(FVector(6.0f, 16.0f, 10.0f));
	// 상호작용 선(Visibility)만 막습니다
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitBox->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dark(TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Emissive(TEXT("/Game/MapGen/Materials/M_MapGen_Emissive.M_MapGen_Emissive"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CardMesh(AKeycardItem::MeshPath);
	auto MakePart = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(HitBox);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		return Part;
	};
	// 슬롯 판: 가로 16cm, 높이 5cm, 두께 1cm의 검은 판. 카드가 들어가는 홈을 가운데 품고 있다고 봅니다
	SlotPlate = MakePart(TEXT("SlotPlate"), Cube.Object);
	SlotPlate->SetRelativeLocation(FVector(0.5f, 0.0f, 0.0f));
	SlotPlate->SetRelativeScale3D(FVector(0.01f, 0.16f, 0.05f));
	if (Emissive.Succeeded()) SlotPlate->SetMaterial(0, Emissive.Object);
	// 슬롯 오른쪽 위의 작은 표시등
	Lamp = MakePart(TEXT("Lamp"), Sphere.Object);
	Lamp->SetRelativeLocation(FVector(1.0f, 10.5f, 2.5f));
	Lamp->SetRelativeScale3D(FVector(0.035f));
	if (Emissive.Succeeded()) Lamp->SetMaterial(0, Emissive.Object);
	// 꽂힌 카드: 카드 면이 수평으로 슬롯에 3cm 들어가고 나머지는 앞으로 나와 있습니다(앞면이 위)
	static ConstructorHelpers::FObjectFinder<USoundBase> Click(TEXT("/Game/Audio/UI/UI_Click.UI_Click"));
	if (Click.Succeeded()) ClickSound = Click.Object;
	Card = MakePart(TEXT("Card"), CardMesh.Object);
	Card->SetRelativeLocationAndRotation(FVector(8.1f * 0.5f - 3.0f, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f));
	Card->SetVisibility(false);
}

void AExitKeySlot::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	// 판은 거의 검게, 표시등은 빛나게 합니다(같은 발광 재질을 세기만 달리 씁니다)
	if (UMaterialInterface* Base = SlotPlate->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Plate = UMaterialInstanceDynamic::Create(Base, this);
		Plate->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
		Plate->SetScalarParameterValue(TEXT("Intensity"), 0.02f);
		SlotPlate->SetMaterial(0, Plate);
	}
	if (UMaterialInterface* Base = Lamp->GetMaterial(0)) LampMaterial = UMaterialInstanceDynamic::Create(Base, this);
	if (LampMaterial) Lamp->SetMaterial(0, LampMaterial);
	CardRestLocation = Card->GetRelativeLocation();
	// 시작할 때 이미 꽂혀 있으면(늦게 들어온 사람) 움직이지 않고 꽂힌 모습으로 둡니다
	if (bCardIn) InsertStartTime = -1.0f;
	OnRep_CardIn();
}

void AExitKeySlot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (InsertStartTime < 0.0f) { SetActorTickEnabled(false); return; }
	// 처음엔 빠르게 밀어 넣다가 끝에서 멈추듯 느려집니다. 다 들어가면 딸깍하며 불이 초록으로 바뀝니다
	const float Alpha = InsertTime > 0.0f ? FMath::Clamp((GetWorld()->GetTimeSeconds() - InsertStartTime) / InsertTime, 0.0f, 1.0f) : 1.0f;
	const float Ease = 1.0f - FMath::Pow(1.0f - Alpha, 3.0f);
	Card->SetRelativeLocation(CardRestLocation + FVector(InsertDistance * (1.0f - Ease), 0.0f, 0.0f));
	if (Alpha < 1.0f) return;
	InsertStartTime = -1.0f;
	SetActorTickEnabled(false);
	if (LampMaterial) LampMaterial->SetVectorParameterValue(TEXT("Color"), ReadyColor);
	if (ClickSound) UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
}

void AExitKeySlot::Setup(AExitGateActor* InExit)
{
	Exit = InExit;
	ForceNetUpdate();
}

void AExitKeySlot::SetCardIn()
{
	if (!HasAuthority() || bCardIn) return;
	bCardIn = true;
	OnRep_CardIn();
	ForceNetUpdate();
}

void AExitKeySlot::OnRep_CardIn()
{
	Card->SetVisibility(bCardIn);
	// 게임 도중 꽂히는 순간이면 카드를 바깥에서부터 밀어 넣고, 불은 다 들어간 뒤 바뀝니다
	const bool bSlide = bCardIn && HasActorBegunPlay() && InsertTime > 0.0f && GetNetMode() != NM_DedicatedServer;
	if (bSlide)
	{
		InsertStartTime = GetWorld()->GetTimeSeconds();
		Card->SetRelativeLocation(CardRestLocation + FVector(InsertDistance, 0.0f, 0.0f));
		SetActorTickEnabled(true);
	}
	if (LampMaterial)
	{
		LampMaterial->SetVectorParameterValue(TEXT("Color"), bCardIn && !bSlide ? ReadyColor : WaitingColor);
		LampMaterial->SetScalarParameterValue(TEXT("Intensity"), LampGlow);
	}
	// 꽂은 뒤에는 조준이 슬롯에 걸리지 않게 해서 안내가 뜨지 않게 합니다
	HitBox->SetCollisionEnabled(bCardIn ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

FText AExitKeySlot::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	if (bCardIn) return FText::GetEmpty();
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (Inventory && Cast<AKeycardItem>(Inventory->GetEquippedItem()))
	{
		bOutActionable = true;
		return FText::FromString(AExitGateActor::GetWipeWarning(GetWorld()) + NSLOCTEXT("Escape", "InsertKeycard", "키카드 꽂기").ToString());
	}
	return NSLOCTEXT("Escape", "NeedKeycard", "탈출구 키카드가 필요합니다");
}

FText AExitKeySlot::GetInteractionText_Implementation() const
{
	return bCardIn ? FText::GetEmpty() : NSLOCTEXT("Escape", "InsertKeycard", "키카드 꽂기");
}

void AExitKeySlot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AExitKeySlot, Exit);
	DOREPLIFETIME(AExitKeySlot, bCardIn);
}
