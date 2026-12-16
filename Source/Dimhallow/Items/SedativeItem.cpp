#include "Items/SedativeItem.h"
#include "DimhallowCharacter.h"
#include "FearComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

ASedativeItem::ASedativeItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupSedative", "진정제 줍기");
	DisplayName = NSLOCTEXT("Item", "Sedative", "진정제");

	// 약통은 +Z로 세워져 있고 피벗이 가운데입니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Sedative/SM_Item_Sedative.SM_Item_Sedative"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_sedative.T_Icon_sedative"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Take(TEXT("/Game/Audio/Items/Sedative_Take.Sedative_Take"));
	if (Take.Succeeded()) TakeSound = Take.Object;

	// 동전을 쥐는 손모양으로, 약통을 세워 엄지와 손가락 사이에 둡니다
	bFixedInView = false;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	HandGripPoint = FVector(-3.0f, 0.0f, -1.0f);
	HandGripRotation = FRotator(0.0f, 90.0f, 0.0f);
	HandFingerCurl = 55.0f;
	HandThumbCurl = 30.0f;
}

void ASedativeItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASedativeItem, bTaking);
}

FText ASedativeItem::GetSlotLabel() const
{
	return bTaking ? FText::Format(NSLOCTEXT("Item", "SedativeTaking", "{0} (먹는 중)"), DisplayName) : DisplayName;
}

void ASedativeItem::StartUse()
{
	if (bTaking) return;
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	const UFearComponent* Fear = Player ? Player->GetFear() : nullptr;
	// 이미 마음이 편하면 먹지 않습니다(아깝게 버리지 않도록)
	if (!Fear || Fear->GetSanityRatio() >= 1.0f) return;
	bTaking = true;
	ForceNetUpdate();
	PlayItemSound(TakeSound);
	GetWorldTimerManager().SetTimer(TakeTimer, this, &ASedativeItem::FinishTake, FMath::Max(TakeDuration, 0.01f), false);
}

void ASedativeItem::StopUse()
{
	// 끝까지 누르지 않으면 먹지 않습니다
	GetWorldTimerManager().ClearTimer(TakeTimer);
	if (!bTaking) return;
	bTaking = false;
	ForceNetUpdate();
}

void ASedativeItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TakeTimer);
	Super::EndPlay(EndPlayReason);
}

void ASedativeItem::FinishTake()
{
	bTaking = false;
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	UFearComponent* Fear = Player ? Player->GetFear() : nullptr;
	if (!Fear || !CanHolderUse()) return;
	Fear->ChangeSanity(Fear->GetSedativeRecovery(), TEXT("took a sedative"));
	UE_LOG(LogDimhallow, Log, TEXT("[Sedative][Server] %s took a sedative"), *Player->GetName());
	// 한 통에 한 번. 슬롯을 비운 뒤 액터를 제거합니다
	if (UInventoryComponent* Inventory = Player->GetInventory()) Inventory->RemoveItem(this);
	Destroy();
}
