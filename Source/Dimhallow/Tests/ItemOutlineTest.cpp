#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemOutlineTest, "Dimhallow.Interaction.ItemOutline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FItemOutlineTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* ItemClass = LoadClass<AInteractionTestActor>(nullptr, TEXT("/Game/Interaction/BP_InteractionTest.BP_InteractionTest_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Item class"), ItemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	// 틱이 없는 테스트 월드라 카메라 시점을 한 번 직접 갱신해야 시선 검사가 캐릭터 눈에서 나갑니다
	PC->SpawnPlayerCameraManager();
	if (!TestNotNull(TEXT("Camera manager"), PC->PlayerCameraManager.Get())) return false;
	PC->SetViewTarget(Character);
	PC->PlayerCameraManager->UpdateCamera(0.0f);
	TestNotNull(TEXT("Outline material exists"), Character->ItemOutlineMaterial.LoadSynchronous());

	// 시선 검사와 같은 시점에서 정면에 아이템을 둡니다. 틱이 없는 월드라 카메라가 눈 높이까지 올라가 있지 않을 수 있습니다
	FVector Eye;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(Eye, ViewRotation);
	AInteractionTestActor* Item = World->SpawnActor<AInteractionTestActor>(ItemClass, Eye + FVector(100, 0, 0), FRotator::ZeroRotator, Spawn);
	// 렌더링/물리 틱이 없는 테스트 월드에서도 시선 검사에 걸리도록 작은 충돌체를 붙입니다.
	UBoxComponent* Query = NewObject<UBoxComponent>(Item);
	Query->SetupAttachment(Item->GetRootComponent());
	Query->SetBoxExtent(FVector(10));
	Query->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Query->SetCollisionResponseToAllChannels(ECR_Ignore);
	Query->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Query->RegisterComponent();
	const UPrimitiveComponent* Mesh = Item->GetItemMesh();
	if (!TestNotNull(TEXT("Item mesh"), Mesh)) return false;

	TestFalse(TEXT("No outline before looking"), Mesh->bRenderCustomDepth);
	Character->UpdateInteractionTarget();
	TestTrue(TEXT("Looked-at item is focused"), Character->FocusedInteractable.Get() == Item);
	TestTrue(TEXT("Looked-at item is outlined"), Mesh->bRenderCustomDepth);
	TestEqual(TEXT("Outline uses the stencil the material reads"), Mesh->CustomDepthStencilValue, ADimhallowCharacter::ItemOutlineStencil);

	// 시선에서 벗어나면 윤곽선이 꺼집니다
	Item->SetActorLocation(Eye + FVector(0, 600, 0));
	Character->UpdateInteractionTarget();
	TestFalse(TEXT("Outline off when looking away"), Mesh->bRenderCustomDepth);

	// 메뉴가 열려 시점 입력이 막히면 E 안내와 함께 윤곽선도 사라집니다
	Item->SetActorLocation(Eye + FVector(100, 0, 0));
	Character->UpdateInteractionTarget();
	TestTrue(TEXT("Outline back when looking again"), Mesh->bRenderCustomDepth);
	PC->SetIgnoreLookInput(true);
	Character->UpdateInteractionTarget();
	TestFalse(TEXT("Outline off while a menu blocks looking"), Mesh->bRenderCustomDepth);
	PC->ResetIgnoreLookInput();

	// 주우면 손에 든 아이템에는 윤곽선이 남지 않습니다
	Character->UpdateInteractionTarget();
	TestTrue(TEXT("Pickup succeeds"), Character->ProcessInteractionRequest(Item));
	Character->UpdateInteractionTarget();
	TestFalse(TEXT("Held item is not outlined"), Mesh->bRenderCustomDepth);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
