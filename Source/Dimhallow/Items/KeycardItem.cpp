#include "Items/KeycardItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Match/RoundState.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* AKeycardItem::MeshPath = TEXT("/Game/Items/Meshes/Keycard/SM_Item_Keycard.SM_Item_Keycard");

AKeycardItem::AKeycardItem()
{
	// 바닥에서 물리로 움직일 때의 무게(키카드)
	ItemMassKg = 0.3f;
	InteractionText = NSLOCTEXT("Item", "PickupKeycard", "탈출구 키카드 줍기");
	DisplayName = NSLOCTEXT("Item", "Keycard", "탈출구 키카드");

	// 카드는 XY 평면에 누워 있고 앞면이 +Z를 봅니다. 바닥에 놓이면 앞면이 위로 보입니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(MeshPath);
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_keycard.T_Icon_keycard"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;

	// 동전과 같은 손모양으로 듭니다(손 자세·손가락은 BP_Item_Valuable_Coin 값 그대로). 카드도 동전처럼 XY 평면에 누운 납작한 물건이라
	// 같은 자리에 두면 엄지와 손가락 사이에 끼워집니다. 손은 동전 그대로 두고, 카드만 자기 면 축(Z)으로 90도 돌려 세로로 세웁니다.
	// 동전 기준으로 손이 잡는 자리(-2.5, 7)는 돌린 카드 축으로 옮기고, 카드 긴 변 끝(6.4)까지 늘립니다
	bFixedInView = false;
	HeldOffset = FTransform(FVector(30.0f, 17.5f, -5.0f));
	const FQuat Portrait = FRotator(0.0f, 90.0f, 0.0f).Quaternion();
	HandGripPoint = Portrait.Inverse().RotateVector(FVector(-2.5f, 7.0f + (6.4f - 4.05f), -3.5f)) + FVector(0.0f, -2.5f, 0.0f);
	HandGripRotation = (FRotator(0.0f, 90.0f, 90.0f).Quaternion() * Portrait).Rotator();
	HandFingerCurl = 45.0f;
	HandThumbCurl = 15.0f;
}

void AKeycardItem::OnPickedUp(APawn* NewHolder)
{
	Super::OnPickedUp(NewHolder);
	// 누구든 카드를 주우면 그때부터 팀 모두의 지도에 탈출구가 나옵니다
	if (!HasAuthority() || !NewHolder) return;
	if (ARoundState* Round = ARoundState::Find(GetWorld())) Round->RevealExitOnMap();
}
