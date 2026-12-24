#include "Items/SedativeItem.h"
#include "GameFramework/GameStateBase.h"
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
	// 바닥에서 물리로 움직일 때의 무게(진정제 병)
	ItemMassKg = 0.4f;
	InteractionText = NSLOCTEXT("Item", "PickupSedative", "진정제 줍기");
	DisplayName = NSLOCTEXT("Item", "Sedative", "진정제");
	// 샷건 탄처럼 여러 통이 한 칸에 겹칩니다
	MaxStack = 99;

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
	HandGripPoint = FVector(-3.0f, 0.0f, -3.0f);
	HandGripRotation = FRotator(0.0f, 90.0f, 0.0f);
	HandFingerCurl = 55.0f;
	// 손가락 마디마다 따로 굽혀 둥근 병(붕대 뭉치) 둘레를 감쌉니다. 손목 각도는 그대로 둡니다. 새끼손가락 쪽일수록 조금 더 굽습니다
	HandFingerJointCurls = { FVector(22.0f, 46.0f, 32.0f), FVector(24.0f, 48.0f, 33.0f), FVector(27.0f, 50.0f, 35.0f), FVector(30.0f, 53.0f, 37.0f) };
	// 3인칭 몸의 손은 1인칭 팔보다 손바닥이 옆에 있어 아이템을 손 안쪽으로 옮깁니다
	ThirdPersonGripShift = FVector(0.0f, 3.5f, 0.0f);
	HandThumbCurl = 30.0f;
}

void ASedativeItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASedativeItem, bTaking);
	DOREPLIFETIME(ASedativeItem, TakeStartTime);
}

FText ASedativeItem::GetSlotLabel() const
{
	return bTaking ? FText::Format(NSLOCTEXT("Item", "SedativeTaking", "{0} (먹는 중)"), WithStackLabel(DisplayName)) : WithStackLabel(DisplayName);
}

void ASedativeItem::StartUse()
{
	if (bTaking) return;
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Holder);
	const UFearComponent* Fear = Player ? Player->GetFear() : nullptr;
	// 이미 마음이 편하면 먹지 않습니다(아깝게 버리지 않도록)
	if (!Fear || Fear->GetFearRatio() <= 0.0f) return;
	bTaking = true;
	TakeStartTime = GetServerTime();
	ForceNetUpdate();
	PlayItemSound(TakeSound);
	GetWorldTimerManager().SetTimer(TakeTimer, this, &ASedativeItem::FinishTake, FMath::Max(TakeDuration, 0.01f), false);
}

double ASedativeItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

bool ASedativeItem::GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const
{
	if (!bTaking) return false;
	// 병을 입으로 가져와 뒤로 젖히고, 알약이 나오게 몇 번 흔듭니다
	const float Time = static_cast<float>(GetServerTime() - TakeStartTime);
	const float Progress = FMath::Clamp(Time / FMath::Max(TakeDuration, 0.01f), 0.0f, 1.0f);
	const float Raise = FMath::SmoothStep(0.0f, TakeRaiseShare, Progress);
	const float Shake = FMath::SmoothStep(TakeRaiseShare, TakeRaiseShare + 0.1f, Progress) * (1.0f - FMath::SmoothStep(0.85f, 1.0f, Progress));
	const float Wobble = FMath::Sin(Time * 38.0f);
	OutShift = TakeHandShift * Raise + FVector(0.0f, 0.0f, 0.8f * Wobble * Shake);
	OutTilt = FRotator(TakeTipAngle * Raise + TakeShakeAngle * Wobble * Shake, 0.0f, 0.0f);
	return true;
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
	Fear->ChangeFear(-Fear->GetSedativeRecovery(), TEXT("took a sedative"));
	UE_LOG(LogDimhallow, Log, TEXT("[Sedative][Server] %s took a sedative"), *Player->GetName());
	// 한 통에 한 번. 겹쳐 있으면 하나만 줄고, 마지막 한 통이면 슬롯을 비운 뒤 액터를 제거합니다
	if (ConsumeOneFromStack()) return;
	if (UInventoryComponent* Inventory = Player->GetInventory()) Inventory->RemoveItem(this);
	Destroy();
}
