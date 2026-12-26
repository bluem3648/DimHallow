// Copyright Epic Games, Inc. All Rights Reserved.

#include "DimhallowCharacter.h"
#include "Shop/RoomBank.h"
#include "Interaction/ShoppingCartActor.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "Interaction/GeneratorBatteryBox.h"
#include "Interaction/ExitKeySlot.h"
#include "Interaction/DoorActor.h"
#include "Items/BatteryItem.h"
#include "PlayerMovementComponent.h"
#include "Match/RoundState.h"
#include "Engine/DamageEvents.h"
#include "Interaction/ExitGateActor.h"
#include "Interaction/ChurchAltarActor.h"
#include "Interaction/ReviveTerminalActor.h"
#include "Interaction/KeycardDispenserActor.h"
#include "Interaction/CommissionTerminal.h"
#include "Interaction/TrashPileActor.h"
#include "Interaction/RitualAltarActor.h"
#include "Interaction/WellWinchActor.h"
#include "Items/RelicItem.h"
#include "Monster/WellGhost.h"
#include "Multiplayer/LobbyLiftActor.h"
#include "Multiplayer/LobbyMapMonitor.h"
#include "Interaction/VendingMachineActor.h"
#include "MapGen/StartLiftActor.h"
#include "Interaction/ShopBoothActor.h"
#include "Net/UnrealNetwork.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Variant_Horror/UI/BloodOverlayWidget.h"
#include "Variant_Horror/UI/DownedDarknessWidget.h"
#include "Components/CapsuleComponent.h"
#include "PlayerBodyPose.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Dimhallow.h"
#include "Interaction/Interactable.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "InputCoreTypes.h"
#include "Items/ItemBase.h"
#include "Items/ShotgunItem.h"
#include "Items/FlashlightItem.h"
#include "Items/MedkitItem.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimTypes.h"
#include "Interaction/GeneratorActor.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/ShellDropWidget.h"
#include "Multiplayer/PlayerOptions.h"
#include "Monster/HealthComponent.h"
#include "Monster/MonsterBase.h"
#include "Variant_Horror/UI/CarriedBarWidget.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/ScopeExit.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Monster/FaceClingerMonster.h"
#include "EngineUtils.h"
#include "NavigationInvokerComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/FootstepNoiseComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FearComponent.h"
#include "Voice/VoiceMimicComponent.h"
#include "FearSymptomComponent.h"
#include "Interaction/UpgradeStationActor.h"

ADimhallowCharacter::ADimhallowCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UPlayerMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// 플레이어는 최대 4명이라 거리와 상관없이 항상 모두에게 복제합니다. 죽거나 탈출한 사람이 멀리 있는 동료를 관전할 수 있어야 합니다.
	bAlwaysRelevant = true;
	// 슬롯 변경은 서버의 인벤토리 컴포넌트만 수행합니다.
	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
	// 맨손으로 바닥 아이템을 잡아 끄는 손. 서버에서만 씁니다
	GrabHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("GrabHandle"));
	static ConstructorHelpers::FObjectFinder<USoundBase> HeavyDrag(TEXT("/Game/Audio/Items/Heavy_DragLoop.Heavy_DragLoop"));
	if (HeavyDrag.Succeeded()) HeavyDragSound = HeavyDrag.Object;
	// 숨겨진 공포 수치. 서버에서 보고 듣는 것에 따라 오르내립니다
	Fear = CreateDefaultSubobject<UFearComponent>(TEXT("Fear"));
	// 공포에 질리면 이 플레이어가 했던 말을 동료에게 다시 내뱉습니다
	VoiceMimic = CreateDefaultSubobject<UVoiceMimicComponent>(TEXT("VoiceMimic"));
	// 환각·비명·엉뚱한 방향·동료가 괴물로 보임
	FearSymptoms = CreateDefaultSubobject<UFearSymptomComponent>(TEXT("FearSymptoms"));
	// 플레이어 주변 40m는 실행 중에 내비메시를 만들어, 괴물이 근처에 나타나고 다가올 수 있게 합니다
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(4000.0f, 6000.0f);
	// Tick에서 바라보는 대상을 계속 갱신할 수 있도록 합니다.
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	// 모든 캐릭터 블루프린트가 같은 기어가기 모션을 쓰도록 기본값을 코드에서 정합니다. 블루프린트에서 바꿀 수 있습니다.
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Crawl(TEXT("/Game/Characters/Player/Anims/A_Player_Crawl.A_Player_Crawl"));
	DownedCrawlAnimation = Crawl.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MaskClaw(TEXT("/Game/Characters/Player/Anims/A_Player_MaskHeadHold.A_Player_MaskHeadHold"));
	MaskClawAnimation = MaskClaw.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ShoulderCarry(TEXT("/Game/Characters/Player/Anims/A_Player_ShoulderCarry.A_Player_ShoulderCarry"));
	if (ShoulderCarry.Succeeded()) ShoulderCarryAnimation = ShoulderCarry.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> KnockDown(TEXT("/Game/Characters/Player/Anims/A_Player_KnockDown.A_Player_KnockDown"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> GetUp(TEXT("/Game/Characters/Player/Anims/A_Player_GetUp.A_Player_GetUp"));
	static ConstructorHelpers::FObjectFinder<USoundBase> KnockDownGroan(TEXT("/Game/Audio/Player/Player_KnockDown.Player_KnockDown"));
	static ConstructorHelpers::FObjectFinder<USoundBase> GetUpEffort(TEXT("/Game/Audio/Player/Player_Revive.Player_Revive"));
	if (KnockDown.Succeeded()) KnockDownAnimation = KnockDown.Object;
	if (GetUp.Succeeded()) GetUpAnimation = GetUp.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Punch(TEXT("/Game/Characters/Player/Anims/A_Player_Punch.A_Player_Punch"));
	static ConstructorHelpers::FObjectFinder<USoundBase> PunchSwing(TEXT("/Game/Audio/Player/Player_PunchSwing.Player_PunchSwing"));
	static ConstructorHelpers::FObjectFinder<USoundBase> PunchHit(TEXT("/Game/Audio/Player/Player_PunchHit.Player_PunchHit"));
	if (Punch.Succeeded()) PunchAnimation = Punch.Object;
	if (PunchSwing.Succeeded()) PunchSwingSound = PunchSwing.Object;
	if (PunchHit.Succeeded()) PunchHitSound = PunchHit.Object;
	if (KnockDownGroan.Succeeded()) KnockDownSound = KnockDownGroan.Object;
	if (GetUpEffort.Succeeded()) GetUpSound = GetUpEffort.Object;
	// heart, crawling, getting up and escaping
	static ConstructorHelpers::FObjectFinder<USoundBase> Heart(TEXT("/Game/Audio/Player/Player_Heartbeat.Player_Heartbeat"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Crawl1(TEXT("/Game/Audio/Player/Player_Crawl_01.Player_Crawl_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Crawl2(TEXT("/Game/Audio/Player/Player_Crawl_02.Player_Crawl_02"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Revive(TEXT("/Game/Audio/Player/Player_Revive.Player_Revive"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Escape(TEXT("/Game/Audio/Interaction/Escape_Success.Escape_Success"));
	HeartbeatSound = Heart.Object;
	if (Crawl1.Succeeded()) CrawlSounds.Add(Crawl1.Object);
	if (Crawl2.Succeeded()) CrawlSounds.Add(Crawl2.Object);
	ReviveSound = Revive.Object;
	EscapeSound = Escape.Object;

	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// 개발용: 3인칭 몸을 둘러보는 카메라입니다. 평소에는 꺼져 있습니다.
	DebugOrbitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("DebugOrbitCamera"));
	DebugOrbitCamera->SetupAttachment(GetCapsuleComponent());
	DebugOrbitCamera->bUsePawnControlRotation = false;
	DebugOrbitCamera->SetAutoActivate(false);

	// 어둠 속에서 발밑과 주변 몇 m만 보이게 하는 약한 보조광입니다. 내 컴퓨터의 내 캐릭터에서만 켭니다(UpdateNearSightLight).
	// 그림자·반사광·안개 산란이 없어 광원으로 드러나지 않고, LightSourceComponent가 없어 빛 괴물도 감지하지 않습니다.
	NearSightLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NearSightLight"));
	NearSightLight->SetupAttachment(GetCapsuleComponent());
	NearSightLight->SetMobility(EComponentMobility::Movable);
	NearSightLight->SetUseInverseSquaredFalloff(false);
	NearSightLight->SetIntensityUnits(ELightUnits::Unitless);
	NearSightLight->SetCastShadows(false);
	NearSightLight->SpecularScale = 0.0f;
	NearSightLight->VolumetricScatteringIntensity = 0.0f;
	NearSightLight->SetUseTemperature(false);
	NearSightLight->SetLightColor(FLinearColor::White);
	NearSightLight->SetVisibility(false);

	// 표현 전용 컴포넌트입니다. 월드 아이템을 재생성하거나 네트워크에 복제하지 않습니다.
	LocalHeldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LocalHeldMesh"));
	LocalHeldMesh->SetupAttachment(FirstPersonMesh);
	LocalHeldMesh->SetOnlyOwnerSee(true);
	LocalHeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LocalHeldMesh->SetGenerateOverlapEvents(false);
	LocalHeldMesh->SetCastShadow(false);
	LocalHeldMesh->SetReceivesDecals(false);
	LocalHeldMesh->SetVisibility(false);
	LocalHeldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;

	// 각 컴퓨터가 복제된 장착 종류로 외형을 구성합니다. 컴포넌트 자체는 복제하지 않습니다.
	ThirdPersonHeldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonHeldMesh"));
	ThirdPersonHeldMesh->SetupAttachment(GetMesh());
	ThirdPersonHeldMesh->SetOwnerNoSee(true);
	ThirdPersonHeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThirdPersonHeldMesh->SetGenerateOverlapEvents(false);
	ThirdPersonHeldMesh->SetCastShadow(false);
	// 바닥 데칼 무늬가 손에 든 아이템에 찍히지 않게 합니다
	ThirdPersonHeldMesh->SetReceivesDecals(false);
	ThirdPersonHeldMesh->SetVisibility(false);
	ThirdPersonHeldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	// 샷건 총열처럼 따로 움직이는 부품과 장전할 때 손에 드는 탄입니다. 손에 든 메시를 따라갑니다.
	auto MakeHeldPart = [this](const TCHAR* Name, USceneComponent* Parent, bool bFirstPerson)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetReceivesDecals(false);
		Part->SetVisibility(false);
		if (bFirstPerson) Part->SetOnlyOwnerSee(true);
		else Part->SetOwnerNoSee(true);
		Part->FirstPersonPrimitiveType = bFirstPerson ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		return Part;
	};
	LocalHeldPartMesh = MakeHeldPart(TEXT("LocalHeldPartMesh"), LocalHeldMesh, true);
	ThirdPersonHeldPartMesh = MakeHeldPart(TEXT("ThirdPersonHeldPartMesh"), ThirdPersonHeldMesh, false);
	LocalHeldPart2Mesh = MakeHeldPart(TEXT("LocalHeldPart2Mesh"), LocalHeldMesh, true);
	ThirdPersonHeldPart2Mesh = MakeHeldPart(TEXT("ThirdPersonHeldPart2Mesh"), ThirdPersonHeldMesh, false);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		LocalReloadShells.Add(MakeHeldPart(*FString::Printf(TEXT("LocalReloadShell%d"), Index), FirstPersonMesh, true));
		ThirdPersonReloadShells.Add(MakeHeldPart(*FString::Printf(TEXT("ThirdPersonReloadShell%d"), Index), GetMesh(), false));
		LocalEjectShells.Add(MakeHeldPart(*FString::Printf(TEXT("LocalEjectShell%d"), Index), FirstPersonMesh, true));
		ThirdPersonEjectShells.Add(MakeHeldPart(*FString::Printf(TEXT("ThirdPersonEjectShell%d"), Index), GetMesh(), false));
	}

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	// 1인칭 월드 표현(WorldSpaceRepresentation)으로 두면 엔진이 숨긴 그림자를 강제로 끄고 방향광 VSM에서만 따로 그려서,
	// 손전등이나 전등 아래에서는 내 그림자가 안 보입니다. 몸은 일반 물체로 두고 숨긴 그림자로 그립니다
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::None;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<float> CVarShotgunReloadPreview(TEXT("Dimhallow.ShotgunReloadPreview"), -1.0f,
	TEXT("Development only: holds the shotgun reload pose at this progress (0 to 1) on every character with a shotgun. Negative plays real reloads"));

static TAutoConsoleVariable<int32> CVarSpectateDebug(TEXT("Dimhallow.SpectateDebug"), 0,
	TEXT("Development only: while a monster carries this player, marks the point the spectator camera turns about and the line out to the camera"));
#endif

namespace
{
	/** Eases from 0 to 1 while Progress goes from Start to End */
	float Phase(float Progress, float Start, float End)
	{
		return FMath::SmoothStep(Start, End, Progress);
	}

	// 샷건 장전의 진행도(0~1)별 동작입니다. 총열이 저절로 열려 헌 탄이 튀어나오고, 왼손이 새 탄 두 발을 넣고, 오른손 반동으로 닫습니다.
	float ReloadBarrelOpen(float Progress)
	{
		return Phase(Progress, 0.10f, 0.20f) * (1.0f - Phase(Progress, 0.76f, 0.84f));
	}

	float ReloadGunPitch(float Progress, float Lift, float Open, float Kick)
	{
		float Pitch = FMath::Lerp(0.0f, Lift, Phase(Progress, 0.0f, 0.10f));
		Pitch = FMath::Lerp(Pitch, Open, Phase(Progress, 0.10f, 0.26f));
		Pitch = FMath::Lerp(Pitch, Kick, Phase(Progress, 0.76f, 0.84f));
		return FMath::Lerp(Pitch, 0.0f, Phase(Progress, 0.84f, 1.0f));
	}

	/** Progress at which the old shells pop out, and until which they fly */
	constexpr float ReloadEjectStart = 0.20f;
	constexpr float ReloadEjectEnd = 0.45f;

	/** How far the left arm comes into the reload: up from rest, and back down after pushing the shells in */
	float ReloadLeftHandIn(float Progress)
	{
		return Phase(Progress, 0.24f, 0.36f) * (1.0f - Phase(Progress, 0.68f, 0.82f));
	}

	/** How far the left hand has brought the shells from below to behind the open chambers, and back away after */
	float ReloadApproach(float Progress)
	{
		return Phase(Progress, 0.30f, 0.50f) * (1.0f - Phase(Progress, 0.66f, 0.78f));
	}

	/** How far the shells have been pushed home */
	float ReloadPush(float Progress)
	{
		return Phase(Progress, 0.52f, 0.64f);
	}

	/** Whether the new shells show: from when the left hand brings them up until the barrels close over them */
	bool AreReloadShellsShown(float Progress)
	{
		return Progress >= 0.30f && Progress < 0.84f;
	}
}

void ADimhallowCharacter::BeginPlay()
{
	Super::BeginPlay();
	// 바닥 자갈·흙 데칼은 바닥 위 약 80 cm까지 투사됩니다. 쓰러지거나 죽어 누운 몸에 바닥 무늬가 찍히지 않게 몸의 모든 메시가 데칼을 받지 않습니다
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts) Part->SetReceivesDecals(false);
	// characters without footsteps of their own, such as the lobby's, get the same steps as in the game
	if (!FindComponentByClass<UFootstepNoiseComponent>())
	{
		UFootstepNoiseComponent* Steps = NewObject<UFootstepNoiseComponent>(this, TEXT("Footsteps"));
		Steps->RegisterComponent();
	}
	// 내 화면에는 내 몸 대신 두 팔만 그립니다. 팔 메시는 몸과 같은 스켈레톤이라 카메라가 붙은 머리뼈와 몸 자세 복사는 그대로 씁니다
	if (FirstPersonMesh && GetNetMode() != NM_DedicatedServer && !FirstPersonArmsMesh.IsNull())
	{
		if (USkeletalMesh* Arms = FirstPersonArmsMesh.LoadSynchronous()) FirstPersonMesh->SetSkeletalMeshAsset(Arms);
		else UE_LOG(LogDimhallow, Warning, TEXT("[FirstPerson] Arms mesh missing: %s"), *FirstPersonArmsMesh.ToString());
	}
	// 내 그림자는 다른 사람에게 보이는 몸이 드리웁니다. 팔만 있는 1인칭 메시가 그림자를 드리우면 팔 그림자가 겹쳐 떠 보입니다
	if (FirstPersonMesh) FirstPersonMesh->SetCastShadow(false);
	// 내 화면에서 숨긴(OwnerNoSee) 몸은 그대로 두면 그림자도 같이 사라지므로, 숨겨도 그림자는 드리우게 합니다.
	// 값만 바꾸면 이미 만들어진 렌더 상태에 반영되지 않으므로 세터로 바꿉니다
	if (GetMesh()) { GetMesh()->SetCastShadow(true); GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None); GetMesh()->SetCastHiddenShadow(true); }
	// 내 화면의 1인칭 몸은 머리를 숨깁니다. 카메라가 머리 안에 있어 위를 보면 모자 챙이 보였습니다.
	if (FirstPersonMesh && FirstPersonMesh->GetBoneIndex(TEXT("head")) != INDEX_NONE) FirstPersonMesh->HideBoneByName(TEXT("head"), PBO_None);
	GetCharacterMovement()->JumpZVelocity = JumpLaunchSpeed;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanJump = true;
	// 캐릭터 블루프린트에 모서리 걸어 내려가기가 꺼져 있어, 올라간 물체에서 점프해야만 내려올 수 있었습니다.
	GetCharacterMovement()->bCanWalkOffLedges = true;
	GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching = true;
	UpdateNearSightLight();
	// 주울 수 있는 아이템의 윤곽선은 각자 화면에서만 그립니다. 바라보는 아이템만 커스텀 스텐실을 켜고, 카메라의 후처리가 그 둘레를 칠합니다.
	if (GetNetMode() != NM_DedicatedServer && FirstPersonCameraComponent)
	{
		if (UMaterialInterface* Outline = ItemOutlineMaterial.LoadSynchronous())
		{
			ItemOutlineInstance = UMaterialInstanceDynamic::Create(Outline, this);
			ItemOutlineInstance->SetVectorParameterValue(TEXT("OutlineColor"), ItemOutlineColor);
			ItemOutlineInstance->SetScalarParameterValue(TEXT("Thickness"), ItemOutlineThickness);
			FirstPersonCameraComponent->PostProcessSettings.AddBlendable(ItemOutlineInstance, 1.0f);
		}
		else
		{
			UE_LOG(LogDimhallow, Warning, TEXT("[Interaction] Item outline material missing: %s"), *ItemOutlineMaterial.ToString());
		}
	}
	// 끌려가는 동안 남은 시간을 보여 주는 바입니다. 게임 모드마다 플레이어 컨트롤러가 달라서
	// 컨트롤러가 아니라 캐릭터에서 만듭니다. 평소에는 아무것도 그리지 않습니다
	if (IsLocallyControlled() && GetNetMode() != NM_DedicatedServer)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && !CarriedBar)
		{
			CarriedBar = CreateWidget<UCarriedBarWidget>(PC, UCarriedBarWidget::StaticClass());
			if (CarriedBar) CarriedBar->AddToPlayerScreen(15);
			UE_LOG(LogDimhallow, Log, TEXT("[CarriedBar] created=%d on %s"), CarriedBar ? 1 : 0, *GetName());
		}
	}
	// 애니메이션이 끝난 뒤 아이템을 든 오른팔 자세를 덧씌웁니다. 1인칭 팔(내 화면)과 몸(다른 사람 화면) 각각에 적용합니다.
	if (GetNetMode() != NM_DedicatedServer)
	{
		BodyHoldPoseHandle = GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::ApplyBodyPose, GetMesh()));
		ArmsHoldPoseHandle = FirstPersonMesh->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::ApplyBodyPose, FirstPersonMesh));
	}
	// Each new pawn receives its own item. Clients receive the inventory through replication.
	if (!HasAuthority() || !StartingItemClass || !Inventory) return;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemBase* Item = GetWorld()->SpawnActor<AItemBase>(StartingItemClass, GetActorTransform(), Spawn);
	if (!Item)
	{
		UE_LOG(LogDimhallow, Error, TEXT("[Inventory][Server] Starting item spawn failed for %s"), *GetName());
		return;
	}
	if (Inventory->TryAddItem(Item) == INDEX_NONE)
	{
		Item->Destroy();
		UE_LOG(LogDimhallow, Warning, TEXT("[Inventory][Server] Starting item could not be added for %s"), *GetName());
		return;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] Starting item granted: %s -> %s"), *GetNameSafe(Item), *GetName());
}

void ADimhallowCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	UpdateNearSightLight();
}

void ADimhallowCharacter::UpdateNearSightLight()
{
	if (!NearSightLight) return;
	NearSightLight->SetRelativeLocation(FVector(0.0f, 0.0f, NearSightHeight));
	NearSightLight->SetAttenuationRadius(NearSightRadius);
	NearSightLight->SetIntensity(NearSightIntensity);
	NearSightLight->SetLightFalloffExponent(NearSightFalloffExponent);
	// 다른 사람 캐릭터의 보조광까지 켜면 주변이 사람 수만큼 밝아지므로 내 화면이 보고 있는 캐릭터 것만 켭니다.
	// 죽거나 탈출해 동료를 관전할 때는 내 것을 끄고 그 동료 것을 켭니다. 관전 대상이 바뀌는 걸 따라가도록 매 틱 확인합니다.
	const APlayerController* LocalPC = GEngine ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	const bool bViewed = LocalPC && (LocalPC->GetViewTarget() == this || (IsLocallyControlled() && !LocalPC->GetViewTarget()));
	NearSightLight->SetVisibility(bViewed && GetNetMode() != NM_DedicatedServer);
}

void ADimhallowCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Space also works when a template mapping context omits JumpAction.
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ADimhallowCharacter::DoJumpStart);
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &ADimhallowCharacter::DoJumpEnd);
		// Preserve configured controller/remapped actions. Repeated jump starts are idempotent.
		if (JumpAction)
		{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ADimhallowCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ADimhallowCharacter::DoJumpEnd);

		}

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADimhallowCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADimhallowCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ADimhallowCharacter::LookInput);

		// 누르는 순간 한 번만 실행합니다. 키를 누르고 있어도 매 프레임 요청하지 않습니다.
		// EnhancedInputComponent는 직접 BindKey 호출을 숨기므로 기본 입력 인터페이스를 사용합니다.
		PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ADimhallowCharacter::InteractInput);
		PlayerInputComponent->BindKey(EKeys::E, IE_Released, this, &ADimhallowCharacter::InteractReleased);
		PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ADimhallowCharacter::SelectFirstSlot);
		PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ADimhallowCharacter::SelectSecondSlot);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ADimhallowCharacter::SelectThirdSlot);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ADimhallowCharacter::SelectFourthSlot);
		PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ADimhallowCharacter::SelectPreviousSlot);
		PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ADimhallowCharacter::SelectNextSlot);
		PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ADimhallowCharacter::DropItemInput);
		PlayerInputComponent->BindKey(EKeys::G, IE_Released, this, &ADimhallowCharacter::DropItemReleased);
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ADimhallowCharacter::UseItemPressed);
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ADimhallowCharacter::UseItemReleased);
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ADimhallowCharacter::GrabPressed);
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ADimhallowCharacter::GrabReleased);
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ADimhallowCharacter::ReloadItemInput);
		PlayerInputComponent->BindKey(EKeys::X, IE_Pressed, this, &ADimhallowCharacter::HolsterInput);
	}
	else
	{
		UE_LOG(LogDimhallow, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void ADimhallowCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void ADimhallowCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis, scaled by the aim sensitivity from the settings
	const float Sensitivity = FMath::Clamp(UPlayerOptions::Get()->AimSensitivity, UPlayerOptions::MinAimSensitivity, UPlayerOptions::MaxAimSensitivity);
	FVector2D LookAxisVector = Value.Get<FVector2D>() * Sensitivity;

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void ADimhallowCharacter::DoAim(float Yaw, float Pitch)
{
	// 둘러보는 동안과 자루에 담겨 끌려가는 동안에는 마우스가 캐릭터 대신 카메라를 돌립니다.
	if (bDebugOrbit || bSpectating)
	{
		DebugOrbitRotation.Yaw += Yaw;
		DebugOrbitRotation.Pitch = FMath::Clamp(DebugOrbitRotation.Pitch + Pitch, -80.0f, 80.0f);
		return;
	}
	// 동료에게 맞아 쓰러져 있는 동안은 시선도 몸을 따라가고 마우스로 돌리지 못합니다
	if (IsKnockedDown()) return;
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ADimhallowCharacter::DoMove(float Right, float Forward)
{
	if (!CanMoveInCurrentState()) return;
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void ADimhallowCharacter::DoJumpStart()
{
	// 기절해 있으면 스페이스바를 길게 눌러 바로 죽을 수 있습니다(E도 같습니다). 구조를 기다리지 않고 관전으로 넘어갑니다
	if (bDowned && !bDead && !bEscaped && !Executor && IsLocallyControlled())
	{
		const APlayerController* DownedPC = Cast<APlayerController>(GetController());
		if (DownedPC && !DownedPC->IsLookInputIgnored() && GiveUpHoldStart < 0.0) GiveUpHoldStart = GetWorld()->GetTimeSeconds();
		return;
	}
	if (IsOutOfPlay()) return;
	if (RepairGenerator)
	{
		// 수리 중에는 스페이스바가 점프 대신 스킬 체크 입력입니다. 한 체크당 한 번만 전송합니다.
		if (IsLocallyControlled() && SkillCheck.bActive && LastSubmittedSkillId != SkillCheck.Id)
		{
			LastSubmittedSkillId = SkillCheck.Id;
			ServerSubmitSkillCheck(SkillCheck.Id, GetRepairClock());
		}
		return;
	}
	// pass Jump to the character
	Jump();
}

void ADimhallowCharacter::DoJumpEnd()
{
	// 기절해 있는 동안 스페이스바를 떼면 포기를 취소합니다
	if (bDowned && IsLocallyControlled()) GiveUpHoldStart = -1.0;
	// pass StopJumping to the character
	StopJumping();
}

void ADimhallowCharacter::UpdateExecutionWake()
{
	if (ExecutionWakeStartTime < 0.0f || !FirstPersonCameraComponent)
	{
		return;
	}

	FPostProcessSettings& Settings = FirstPersonCameraComponent->PostProcessSettings;
	const float Time = (GetWorld()->GetTimeSeconds() - ExecutionWakeStartTime) / FMath::Max(ExecutionWakeTime, 0.1f);
	if (Time >= 1.0f || IsBeingExecuted())
	{
		// clear: hand the view back as it was
		ExecutionWakeStartTime = -1.0f;
		Settings.bOverride_ColorSaturation = false;
		Settings.bOverride_ColorGain = false;
		Settings.bOverride_VignetteIntensity = false;
		Settings.bOverride_DepthOfFieldFocalDistance = false;
		Settings.bOverride_DepthOfFieldDepthBlurRadius = false;
		Settings.bOverride_DepthOfFieldDepthBlurAmount = false;
		Settings.bOverride_DepthOfFieldFstop = false;
		return;
	}

	// strongest at first, easing off. Each heartbeat pulses the dark edges in and the colour out a little
	const float Left = 1.0f - FMath::SmoothStep(0.0f, 1.0f, Time);
	const float Beat = ExecutionWakeHeartbeats > 0 ? FMath::Pow(FMath::Max(FMath::Sin(Time * ExecutionWakeHeartbeats * UE_PI), 0.0f), 6.0f) : 0.0f;
	const float Strength = FMath::Clamp(Left + Beat * 0.35f * Left, 0.0f, 1.0f);

	const float Saturation = FMath::Lerp(1.0f, ExecutionWakeSaturation, Strength);
	const float Gain = FMath::Lerp(1.0f, ExecutionWakeBrightness, Strength);
	Settings.bOverride_ColorSaturation = true;
	Settings.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.0f);
	Settings.bOverride_ColorGain = true;
	Settings.ColorGain = FVector4(Gain, Gain, Gain, 1.0f);
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = FMath::Lerp(0.4f, ExecutionWakeVignette, Strength);

	// out of focus: everything past a hand's length is blurred, sharpening as it clears
	Settings.bOverride_DepthOfFieldFocalDistance = true;
	Settings.DepthOfFieldFocalDistance = FMath::Lerp(10000.0f, 30.0f, Strength);
	Settings.bOverride_DepthOfFieldFstop = true;
	Settings.DepthOfFieldFstop = FMath::Lerp(32.0f, 1.2f, Strength);
	Settings.bOverride_DepthOfFieldDepthBlurRadius = true;
	Settings.DepthOfFieldDepthBlurRadius = ExecutionWakeBlur * Strength;
	Settings.bOverride_DepthOfFieldDepthBlurAmount = true;
	Settings.DepthOfFieldDepthBlurAmount = 1.0f;
	FirstPersonCameraComponent->PostProcessBlendWeight = 1.0f;
}

void ADimhallowCharacter::UpdateClingRed()
{
	APlayerController* Viewer = GetFirstPersonViewer();
	if (!FirstPersonCameraComponent || !Viewer)
	{
		return;
	}
	FPostProcessSettings& Settings = FirstPersonCameraComponent->PostProcessSettings;
	const AFaceClingerMonster* Mask = Cast<AFaceClingerMonster>(ClingingMask);
	const float Progress = Mask ? Mask->GetOwnViewClingProgress() : 0.0f;

	// the execution: the view floods red, then goes black until they come round downed
	FVector2D ExecuteGain;
	if (Mask && ExecutionWakeStartTime < 0.0f && Mask->GetOwnViewExecuteGain(ClingRedGreenBlueGain, ExecuteGain))
	{
		Settings.bOverride_ColorGain = true;
		Settings.ColorGain = FVector4(ExecuteGain.X, ExecuteGain.Y, ExecuteGain.Y, 1.0f);
		FirstPersonCameraComponent->PostProcessBlendWeight = 1.0f;
		bClingRedApplied = true;
		bClingExecuteDark = ExecuteGain.X < 0.05f;
		return;
	}
	if (!Mask && bClingExecuteDark)
	{
		// let go once they are down: out of the dark into the same dim, blurred coming round as after any other execution
		bClingExecuteDark = false;
		bClingRedApplied = false;
		Settings.bOverride_ColorGain = false;
		if (Viewer->PlayerCameraManager)
		{
			Viewer->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, ExecutionRecoverFadeTime, FLinearColor::Black, false, false);
		}
		ExecutionWakeStartTime = GetWorld()->GetTimeSeconds();
		return;
	}
	// the execution's wake-up owns the colour while it plays
	if (Progress <= ClingRedStartProgress || ExecutionWakeStartTime >= 0.0f)
	{
		if (bClingRedApplied)
		{
			bClingRedApplied = false;
			if (ExecutionWakeStartTime < 0.0f) Settings.bOverride_ColorGain = false;
		}
		return;
	}

	// redder and redder, and in the last stretch it throbs with a heartbeat
	float Red = FMath::SmoothStep(ClingRedStartProgress, 1.0f, Progress);
	const float Late = FMath::Clamp((Progress - 0.8f) / 0.2f, 0.0f, 1.0f);
	Red = FMath::Clamp(Red * (1.0f - 0.15f * Late * FMath::Pow(FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * ClingRedPulseRate * UE_PI)), 4.0f)), 0.0f, 1.0f);
	const float GreenBlue = FMath::Lerp(1.0f, ClingRedGreenBlueGain, Red);
	Settings.bOverride_ColorGain = true;
	Settings.ColorGain = FVector4(1.0f, GreenBlue, GreenBlue, 1.0f);
	FirstPersonCameraComponent->PostProcessBlendWeight = 1.0f;
	bClingRedApplied = true;
}

void ADimhallowCharacter::UpdateDownedDarkness()
{
	// the player's own screen, or the screen of someone spectating them
	APlayerController* PC = GetFirstPersonViewer();
	const bool bShow = PC && bDowned && !bDead && !bEscaped;
	if (DownedDarkness && DownedDarkness->GetOwningPlayer() != PC)
	{
		DownedDarkness->RemoveFromParent();
		DownedDarkness = nullptr;
	}
	if (!bShow)
	{
		if (DownedDarkness)
		{
			DownedDarkness->RemoveFromParent();
			DownedDarkness = nullptr;
		}
		return;
	}
	if (!DownedDarkness)
	{
		DownedDarkness = CreateWidget<UDownedDarknessWidget>(PC, UDownedDarknessWidget::StaticClass());
		if (!DownedDarkness) return;
		DownedDarkness->SetVisibility(ESlateVisibility::HitTestInvisible);
		// under the HUD, so the time left and the revive prompt stay readable
		DownedDarkness->AddToPlayerScreen(5);
	}

	// 0 just after going down, 1 when the time to be revived runs out. Without a time limit it stays at the start
	const float Remaining = GetBleedOutRemaining();
	const float Elapsed = Remaining >= 0.f && BleedOutTime > 0.f ? 1.f - FMath::Clamp(Remaining / BleedOutTime, 0.f, 1.f) : 0.f;
	const float Closing = 1.f - Elapsed;
	// each heartbeat pulls the darkness in for a moment
	const float Beat = FMath::Exp(-(GetWorld()->GetTimeSeconds() - LastHeartbeatTime) * 8.f);
	const float Radius = DownedClearRadius * Closing * (1.f - DownedHeartbeatPulse * Beat);
	const float Feather = FMath::Max(DownedDarknessFeather * FMath::Lerp(0.35f, 1.f, Closing), 0.02f);
	const float Center = FMath::SmoothStep(DownedCenterDarkenStart, 1.f, Elapsed);
	DownedDarkness->SetDarkness(Radius, Feather, Center);
}

void ADimhallowCharacter::UpdateBlood(float DeltaSeconds)
{
	const float Target = BloodTarget;
	BloodTarget = 0.0f;

	// drawn on the screen of whoever looks through these eyes here: the player, or someone spectating them
	APlayerController* PC = GetFirstPersonViewer();
	if (BloodOverlay && BloodOverlay->GetOwningPlayer() != PC)
	{
		BloodOverlay->RemoveFromParent();
		BloodOverlay = nullptr;
	}
	if (!PC)
	{
		return;
	}

	// a new wound shows at once; the blood then dries away slowly
	const bool bNewWound = Target > BloodAmount + 0.05f;
	BloodAmount = Target >= BloodAmount ? Target : FMath::Max(Target, BloodAmount - BloodFadeSpeed * DeltaSeconds);

	// a new wound washes the whole view red, which clears quickly, easing off as it goes, while the blood stays on the edges
	BloodWash = bNewWound ? FMath::Max(BloodWash, Target) : FMath::Max(0.0f, BloodWash - BloodWashFadeSpeed * DeltaSeconds * FMath::Max(BloodWash, 0.25f));

	if (!BloodOverlay && (BloodAmount > KINDA_SMALL_NUMBER || BloodWash > KINDA_SMALL_NUMBER))
	{
		BloodOverlay = CreateWidget<UBloodOverlayWidget>(PC, UBloodOverlayWidget::StaticClass());
		if (BloodOverlay)
		{
			BloodOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
			BloodOverlay->AddToPlayerScreen(90);
		}
	}
	if (BloodOverlay)
	{
		BloodOverlay->SetAmount(BloodAmount);
		BloodOverlay->SetWash(BloodWash * BloodWashOpacity);
	}
}

void ADimhallowCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
	if (GrabbedItem && HasAuthority()) UpdateGrabOnServer(DeltaSeconds);
	if (GrabPutAwaySlot != INDEX_NONE && IsLocallyControlled()) UpdateRedrawAfterGrab();
	if (PushingCart && HasAuthority()) UpdateCartPushOnServer(DeltaSeconds);
	// 무거운 물건을 끄는 소리는 각자 컴퓨터에서 물건이 움직인 만큼 냅니다
	if (IsValid(GrabbedItem) && IsDraggedAlongGround(GrabbedItem)) DraggingSound.Update(GrabbedItem->GetFloorBody(), HeavyDragSound, DeltaSeconds, GrabDragMoveSpeedLight, HeavyDragSoundRadius);
	else DraggingSound.Stop();
	UpdateExecutionWake();
	// 가면 괴물이 얼굴에 붙어 있는 동안 화면 가장자리 피가 계속 맥박치듯 번집니다
	if (ClingingMask && GetFirstPersonViewer())
		BloodTarget = FMath::Max(BloodTarget, ClingBlood * (0.85f + 0.15f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.0f)));
	// 동료에게 맞아 쓰러지면 화면 가장자리에 피가 확 번지고, 일어나는 동안 서서히 걷힙니다
	BloodTarget = FMath::Max(BloodTarget, PendingHitBlood);
	PendingHitBlood = 0.0f;
	if (IsKnockedDown() && GetFirstPersonViewer())
		BloodTarget = FMath::Max(BloodTarget, KnockDownBlood * (1.0f - FMath::SmoothStep(GetKnockDownFallLength(), GetKnockDownTotalLength(), GetKnockDownElapsed())));
	UpdateBlood(DeltaSeconds);
	if (GiveUpHoldStart >= 0.0)
	{
		const APlayerController* DownedPC = Cast<APlayerController>(GetController());
		if (!bDowned || bDead || Executor || !DownedPC || DownedPC->IsLookInputIgnored()) GiveUpHoldStart = -1.0;
		else if (GetGiveUpProgress() >= 1.0f) { GiveUpHoldStart = -1.0; ServerGiveUp(); }
	}
	UpdateClingRed();
	UpdateDownedDarkness();
	UpdateMaskClaw(DeltaSeconds);
	UpdateUseAnimation();
	UpdateCarriedTeammate();
	UpdateShoulderCarry(DeltaSeconds);
	// 쓰러진 동료를 보며 E를 다 누르고 있으면 어깨에 멥니다. 눈을 돌리거나 동료를 멜 수 없게 되면 처음부터 다시 누릅니다
	if (CarryHoldStart >= 0.0)
	{
		ADimhallowCharacter* Target = CarryHoldTarget.Get();
		if (!IsLocallyControlled() || !Target || FindCarryableTeammate() != Target)
		{
			CarryHoldStart = -1.0;
			CarryHoldTarget.Reset();
		}
		else if (GetCarryHoldProgress() >= 1.0f)
		{
			CarryHoldStart = -1.0;
			CarryHoldTarget.Reset();
			ServerSetCarriedTeammate(Target);
		}
	}
	UpdateKnockDown(DeltaSeconds);
	UpdatePunch(DeltaSeconds);
	HoldPoseAlpha = FMath::FInterpConstantTo(HoldPoseAlpha, ShouldHoldItemForward() ? 1.0f : 0.0f, DeltaSeconds, HoldPoseBlendSpeed);
	GrabPoseAlpha = FMath::FInterpConstantTo(GrabPoseAlpha, IsGrabbing() && !IsOutOfPlay() && !IsKnockedDown() ? 1.0f : 0.0f, DeltaSeconds, GrabPoseBlendSpeed);
	TwoHandAlpha = FMath::FInterpConstantTo(TwoHandAlpha, ShouldHoldItemForward() && IsHoldingTwoHanded() ? 1.0f : 0.0f, DeltaSeconds, HoldPoseBlendSpeed);
	UpdateHeldItemGrip(LocalHeldMesh, HeldItemOffset, DisplayedItemClass);
	UpdateHeldItemGrip(ThirdPersonHeldMesh, ThirdPersonHeldItemOffset, ThirdPersonDisplayedItemClass);
	if (bDebugOrbit) UpdateDebugOrbitCamera();
	if (bSpectating) UpdateSpectateCamera(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateNearSightLight();
		// 이 컴퓨터에서 이 캐릭터의 눈으로 보는 화면이 생기거나 없어지면(관전 시작·전환), 화면에만 보이던 것들을 다시 맞춥니다
		const bool bViewedHere = GetFirstPersonViewer() != nullptr;
		if (bViewedHere != bWasViewedHere)
		{
			bWasViewedHere = bViewedHere;
			OnFirstPersonViewerChanged();
		}
	}
	UpdateMaskPull(DeltaSeconds);
	UpdateRepairPose(DeltaSeconds);
	UpdateDownedAnimation();
	UpdateDownedSounds();
	UpdateRepairViewLimit();
	if (bDropKeyHeld && IsLocallyControlled())
	{
		// G를 일정 시간 이상 누르고 있고 샷건이나 탄약을 들고 있으면 탄 수 고르기로 바뀝니다
		const int32 Held = Inventory->GetDroppableShells();
		if (!bChoosingShells && Held > 0 && FPlatformTime::Seconds() - DropKeyDownTime >= ShellDropHoldTime) BeginChoosingShells();
		if (bChoosingShells)
		{
			ShellDropCount = FMath::Clamp(ShellDropCount, 0, Held);
			if (ShellDropWidget) ShellDropWidget->SetCounts(ShellDropCount, Held);
		}
	}
	else if (bChoosingShells)
	{
		EndChoosingShells();
	}
	// 처형당하는 동안 내 시선은 괴물 머리를 향합니다. 자루에 담겨 끌려갈 때는 관전 카메라가 대신합니다.
	// 관전하는 사람 화면에서도 본인 화면과 똑같이 계산합니다. 전해 받은 시선을 따라가면 괴물 머리에 고정된 화면이 늦게 따라와 흔들립니다
	bExecutionViewDrivenHere = false;
	APlayerController* ExecutionViewer = Executor && !bSpectating ? GetFirstPersonViewer() : nullptr;
	if (ExecutionViewer)
	{
		// 처음에는 괴물 눈을, 고개를 들며 입을 벌리면 그 입을 올려다봅니다.
		const AMonsterBase* Monster = Cast<AMonsterBase>(Executor);
		const FVector Eyes = FirstPersonCameraComponent->GetComponentLocation();
		const FVector Target = Monster ? Monster->GetExecuteLookTarget() : Executor->GetActorLocation();
		if (!bExecutionBlackout)
		{
			FRotator Now;
			if (Monster && Monster->LocksVictimView())
			{
				// 머리에 붙은 시선은 괴물 자세가 끝난 뒤 RefreshExecutionView에서 다시 맞춥니다. 여기서도 한 번 맞춰 둡니다
				bViewLockedToMonster = true;
				RefreshExecutionView();
				Now = GetDrivenView();
			}
			else
			{
				// 잡히는 순간 바로 괴물 쪽을 봅니다. 그 뒤에는 대상을 따라 부드럽게 움직입니다(던져진 뒤에도 튀지 않게).
				bViewLockedToMonster = false;
				bViewHeadAxisTaken = false;
				FRotator Wanted = (Target - Eyes).Rotation();
				Wanted.Roll = Monster ? Monster->GetExecuteViewRoll() : 0.0f;
				// 우물 귀신은 거꾸로 날아도 얼굴이 똑바로 보이게 화면을 같이 돌리고, 우물에 들어가면 바닥을 내려다보게 합니다
				const AWellGhost* Ghost = Cast<AWellGhost>(Executor);
				if (Ghost) Wanted = Ghost->GetVictimView(Eyes);
				// 얼굴을 보는 동안은 귀신이 움직인 뒤 직접 시선을 맞추므로(SetExecutionView) 여기서는 그대로 둡니다
				if (Ghost && bExecutionLookSnapped && Ghost->DrivesVictimView(Eyes)) Now = GetDrivenView();
				else Now = bExecutionLookSnapped ? FMath::RInterpTo(GetDrivenView(), Wanted, DeltaSeconds, ExecutionLookSpeed) : Wanted;
			}
			SetDrivenView(Now);
			bExecutionLookSnapped = true;
			// 뿔이 박히는 순간과 흔들릴 때, 거미 손이 붙잡을 때 화면 가장자리에 피가 번집니다
			BloodTarget = FMath::Max(BloodTarget, Monster ? Monster->GetVictimHurtFlash() : 0.0f);
		}
		// 괴물마다 정한 순간에 화면을 까맣게 바꿉니다(빛 괴물은 입이 머리를 덮기 직전, 사슴은 바닥에 떨어지는 순간).
		// 괴물 몸속이 보이기 전에 가립니다.
		const bool bClose = Monster && Monster->ShouldBlackOutVictim(Eyes);
		if (bClose && !bExecutionBlackout && ExecutionViewer->PlayerCameraManager)
		{
			bExecutionBlackout = true;
			ExecutionViewer->PlayerCameraManager->StartCameraFade(0.f, 1.f, ExecutionBlackoutFadeTime, FLinearColor::Black, false, true);
		}
	}
	// 다른 사람이 든 손전등은 얼굴이 아니라 손에 든 손전등의 렌즈에서 빛이 나가게 합니다.
	if (AFlashlightItem* Flashlight = Cast<AFlashlightItem>(Inventory ? Inventory->GetEquippedItem() : nullptr))
	{
		if ((!IsViewedInFirstPersonHere() || bDebugOrbit) && ThirdPersonHeldMesh->IsVisible()) Flashlight->PlaceBeamAt(ThirdPersonHeldMesh->GetComponentTransform());
		else Flashlight->RestoreBeam();
	}
	// 장전 진행도는 서버 시각 기준이라 모든 컴퓨터에서 같은 동작을 그립니다.
	const AShotgunItem* Gun = Cast<AShotgunItem>(Inventory ? Inventory->GetEquippedItem() : nullptr);
	ReloadProgress = Gun && ShouldHoldItemForward() ? Gun->GetReloadProgress() : -1.0f;
#if !UE_BUILD_SHIPPING
	if (Gun && ShouldHoldItemForward() && CVarShotgunReloadPreview.GetValueOnGameThread() >= 0.0f)
	{
		ReloadProgress = FMath::Min(CVarShotgunReloadPreview.GetValueOnGameThread(), 1.0f);
	}
#endif
	UpdateReloadVisuals(LocalHeldPartMesh, LocalHeldPartBase, LocalReloadShells, LocalEjectShells, FirstPersonMesh);
	UpdateReloadVisuals(ThirdPersonHeldPartMesh, ThirdPersonHeldPartBase, ThirdPersonReloadShells, ThirdPersonEjectShells, GetMesh());
	UpdateHeldPartTurns();
    if (!ARoundState::IsPlaying(GetWorld()))
    {
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
    }

	if (HasAuthority() && bDisconnectDropPending)
	{
		// 배치할 공간이 없으면 소지 데이터를 유지하고 1초마다 다시 시도합니다.
		DisconnectDropRetrySeconds -= DeltaSeconds;
		if (DisconnectDropRetrySeconds <= 0.0f && !GetWorld()->bIsTearingDown &&
			GetWorld()->NextURL.IsEmpty() && !GetWorld()->IsInSeamlessTravel())
		{
			DisconnectDropRetrySeconds = 1.0f;
			if (Inventory->DropAllItems()) Destroy();
		}
		return;
	}

	// 소유권 변경도 처리합니다. 실제 메시 갱신은 표시할 아이템 종류가 바뀔 때만 합니다.
	RefreshLocalHeldItem();

    // 내 화면에서 조작하는 캐릭터만 검사합니다.
    // 다른 플레이어의 캐릭터가 내 시선 탐지를 실행하면 안 됩니다.
    if (!IsLocallyControlled())
    {
		// 카메라는 소유한 컴퓨터에서만 시선을 따라갑니다. 그 외에는 직접 맞춰야
		// 카메라에 붙은 손전등·총구가 서버의 괴물 판정과 다른 플레이어 화면에서 올바른 방향을 향합니다.
		FRotator AimRotation = GetController() ? GetControlRotation() : GetBaseAimRotation();
		// 관전하는 사람 화면에서는 그 사람이 보낸 시선(기울기 포함)을 부드럽게 따라가, 처형 중 괴물 머리에 고정된 시선이나
		// 가면을 떼어 주며 마주 보는 시선까지 본인 화면과 같게 보입니다
		if (bExecutionViewDrivenHere)
		{
			// 처형 중 시선은 위에서 이 컴퓨터가 직접 계산해 이미 맞췄습니다
			return;
		}
		if (GetFirstPersonViewer() && !ReplicatedViewRotation.IsZero())
		{
			SpectatedViewRotation = bSpectatedViewKnown
				? FMath::RInterpTo(SpectatedViewRotation, ReplicatedViewRotation, DeltaSeconds, SpectateViewFollowSpeed)
				: ReplicatedViewRotation;
			bSpectatedViewKnown = true;
			AimRotation = SpectatedViewRotation;
		}
		FirstPersonCameraComponent->SetWorldRotation(AimRotation);
        return;
    }
	SendViewRotation();

	// 기절 시 자기 시점, 탈출 시 관전 시점을 유지하며 상호작용은 중단합니다.
	if (bDowned || bEscaped)
	{
		RefreshSpectateView();
		return;
	}

    UpdateInteractionTarget();

	// 보던 손잡이가 대상에서 빠지면(귀신이 손잡이를 낚아챘거나 시선을 돌렸으면) E를 누르고 있어도 감기를 놓습니다
	if (bCrankingWinch && !Cast<AWellWinchActor>(FocusedInteractable.Get()))
	{
		bCrankingWinch = false;
		ServerCrankWinch(nullptr);
	}
	// 뒤지던 더미에서 눈을 돌리면 그만둡니다
	if (bSearchingTrash && !Cast<ATrashPileActor>(FocusedInteractable.Get()))
	{
		bSearchingTrash = false;
		ServerSearchTrash(nullptr);
	}
	// 의식 중에 제단에서 눈을 돌리면 그만둡니다
	if (bChantingRitual && !Cast<ARitualAltarActor>(FocusedInteractable.Get()))
	{
		bChantingRitual = false;
		ServerChantRitual(nullptr);
	}
}

/** True for a dead monster's body, which has nothing to do and must not block the aim at what lies behind or under it */
static bool IsMonsterCorpse(const AActor* Actor)
{
	const AMonsterBase* Monster = Cast<AMonsterBase>(Actor);
	return Monster && Monster->IsDead();
}

void ADimhallowCharacter::UpdateInteractionTarget()
{
    AActor* NewTarget = nullptr;

    APlayerController* PC = Cast<APlayerController>(GetController());

    // 현재 로비 메뉴는 열릴 때 시점 입력을 차단합니다.
    // 그동안은 탐지도 중단하고 기존 대상을 해제합니다.
    if (PC && !PC->IsLookInputIgnored())
    {
        FVector ViewLocation;
        FRotator ViewRotation;

        // 실제 플레이어 시점의 위치와 방향을 가져옵니다.
        PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

        const FVector TraceEnd =
            ViewLocation + ViewRotation.Vector() * InteractionDistance;

        FCollisionQueryParams QueryParams;

        // 자신의 몸이나 팔이 검사에 걸리지 않도록 제외합니다.
        QueryParams.AddIgnoredActor(this);

        FHitResult Hit;

        // 시점에서 정면으로 선을 쏴서 가장 먼저 막는 물체를 찾습니다.
        // Visibility를 막는 벽이 있으면 그 뒤 아이템은 탐지되지 않습니다.
        bool bHit = GetWorld()->LineTraceSingleByChannel(
            Hit,
            ViewLocation,
            TraceEnd,
            ECC_Visibility,
            QueryParams
        );
        // 시체는 할 일이 없으므로 뚫고 봅니다. 시체에 가린 전리품을 겨눌 수 있어야 합니다
        for (int32 Try = 0; Try < 4 && bHit && IsMonsterCorpse(Hit.GetActor()); ++Try)
        {
            QueryParams.AddIgnoredActor(Hit.GetActor());
            bHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams);
        }

        if (bHit)
        {
            AActor* HitActor = Hit.GetActor();

            // 부딪힌 물체가 상호작용 인터페이스를 구현했는지 확인합니다.
            if (IsValid(HitActor) &&
                HitActor->GetClass()->ImplementsInterface(
                    UInteractable::StaticClass()))
            {
                NewTarget = HitActor;
            }
        }
    }

    // 로그가 매 프레임 쌓이지 않도록 대상이 바뀔 때만 출력합니다.
    if (FocusedInteractable.Get() != NewTarget)
    {
        SetFocusedInteractable(NewTarget);

        if (IsValid(NewTarget))
        {
            // Execute_를 사용해야 블루프린트에서 재정의한 구현도 호출됩니다.
            const FText Prompt =
                IInteractable::Execute_GetInteractionText(NewTarget);

            UE_LOG(
                LogDimhallow,
                Log,
                TEXT("[Interaction] Target: %s / Prompt: %s"),
                *NewTarget->GetName(),
                *Prompt.ToString()
            );
        }
        else
        {
            UE_LOG(
                LogDimhallow,
                Log,
                TEXT("[Interaction] Target cleared")
            );
        }
    }

	// 창구 하나가 자리 여섯 개를 팔기 때문에, 대상이 그대로여도 겨누는 자리는 매 프레임 바뀝니다.
	if (const AShopBoothActor* Booth = Cast<AShopBoothActor>(NewTarget))
	{
		Booth->ShowAimedOutline(this, ItemOutlineStencil);
	}
}

void ADimhallowCharacter::SetFocusedInteractable(AActor* NewTarget)
{
	SetItemOutline(FocusedInteractable.Get(), false);
	FocusedInteractable = NewTarget;
	SetItemOutline(NewTarget, true);
}

void ADimhallowCharacter::SetItemOutline(AActor* Target, bool bOutlined) const
{
	// 창구는 겨누는 자리만 칠하므로 매 프레임 따로 갱신합니다. 여기서는 시선이 떠날 때 지우는 것만 맡습니다.
	if (const AShopBoothActor* Booth = Cast<AShopBoothActor>(Target))
	{
		if (!bOutlined) Booth->ShowAimedOutline(nullptr, ItemOutlineStencil);
		return;
	}

	// 바닥에 놓여 E로 주울 수 있는 아이템만 둘레를 칠합니다. 상점·발전기 같은 다른 상호작용 대상은 그대로 둡니다.
	const AItemBase* Item = Cast<AItemBase>(Target);
	if (!IsValid(Item) || (bOutlined && Item->GetHolder()))
	{
		return;
	}
	TInlineComponentArray<UPrimitiveComponent*> Parts(Target);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetCustomDepthStencilValue(ItemOutlineStencil);
		Part->SetRenderCustomDepth(bOutlined);
	}
}

void ADimhallowCharacter::InteractInput()
{
	// 기절해 있으면 E(또는 스페이스바)를 길게 눌러 바로 죽을 수 있습니다(구조를 기다리지 않고 관전으로)
	if (bDowned && !bDead && !bEscaped && !Executor && IsLocallyControlled())
	{
		const APlayerController* DownedPC = Cast<APlayerController>(GetController());
		if (DownedPC && !DownedPC->IsLookInputIgnored()) GiveUpHoldStart = GetWorld()->GetTimeSeconds();
		return;
	}
	if (IsOutOfPlay() || IsKnockedDown()) return;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	// 내 캐릭터만 처리하며, 메뉴가 열려 시점 입력이 차단된 동안은 무시합니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return;
	}

	if (RepairGenerator) { CancelRepair(); return; }
	// 얼굴에 가면 괴물이 붙은 동료가 가까이 있으면 E를 누르고 있는 동안 떼어 냅니다
	if (ADimhallowCharacter* Victim = FindClingedTeammate())
	{
		bPullingMask = true;
		ServerPullMask(Victim);
		return;
	}
	// 어깨에 멘 동료는 E로 앞에 내려놓습니다
	if (CarriedTeammate)
	{
		ServerSetCarriedTeammate(nullptr);
		return;
	}
	// 쓰러진 동료를 보며 E를 꾹 누르면 어깨에 멥니다(Tick에서 다 눌렀는지 봅니다)
	if (ADimhallowCharacter* Downed = FindCarryableTeammate())
	{
		CarryHoldStart = GetWorld()->GetTimeSeconds();
		CarryHoldTarget = Downed;
		return;
	}
	// 이전 프레임의 대상을 신뢰하지 않고, 키를 누른 시점의 거리와 시선을 재검사합니다.
	UpdateInteractionTarget();
	AActor* Target = FocusedInteractable.Get();
	if (!IsValid(Target))
	{
		return;
	}
	// 로비 행선지 모니터는 서버에 묻지 않고 이 컴퓨터에서 화면을 들여다봅니다. 고르는 건 방장 컴퓨터(서버)에서만 됩니다
	if (ALobbyMapMonitor* Monitor = Cast<ALobbyMapMonitor>(Target))
	{
		Monitor->BeginLocalUse(this);
		return;
	}
	// 쉘터의 의뢰 단말기도 이 컴퓨터에서 화면을 들여다봅니다. 수주와 포기는 플레이어 컨트롤러가 서버에 보냅니다
	if (ACommissionTerminal* CommissionTerminal = Cast<ACommissionTerminal>(Target))
	{
		CommissionTerminal->BeginLocalUse(this);
		return;
	}
	// 우물 손잡이는 E를 누르고 있는 동안 돌립니다
	if (AWellWinchActor* Winch = Cast<AWellWinchActor>(Target))
	{
		bCrankingWinch = true;
		ServerCrankWinch(Winch);
		return;
	}
	// 쓰레기 더미는 E를 누르고 있는 동안 뒤집니다
	if (ATrashPileActor* Trash = Cast<ATrashPileActor>(Target))
	{
		bSearchingTrash = true;
		ServerSearchTrash(Trash);
		return;
	}
	// 의식 제단: 재물이 올라가 있으면 E를 누르고 있는 동안 의식을 치르고, 아니면 들고 있는 재물을 올립니다
	if (ARitualAltarActor* RitualAltar = Cast<ARitualAltarActor>(Target))
	{
		if (RitualAltar->IsReadyForRitual())
		{
			bChantingRitual = true;
			ServerChantRitual(RitualAltar);
			return;
		}
		bool bActionable = false;
		RitualAltar->GetPromptFor(this, bActionable);
		if (bActionable) ServerRequestInteract(Target);
		return;
	}

	// 이 로그는 E키를 누른 플레이어 쪽에서 출력합니다.
	UE_LOG(
		LogDimhallow,
		Log,
		TEXT("[Interaction] Sending interaction request: %s"),
		*Target->GetName()
	);

	// 상점은 방 돈이 모자라 보이면 요청을 보내지 않습니다. 돈은 서버가 방 돈에서 뺍니다.
	if (const auto* Shop = Cast<AVendingMachineActor>(Target))
		if (!Shop->CanBuyLocally()) return;
	// 창구도 같습니다. 어느 자리를 겨누는지는 내 화면의 시선으로 먼저 보고, 서버가 다시 확인합니다.
	if (const auto* Booth = Cast<AShopBoothActor>(Target))
		if (!Booth->CanBuyLocally()) return;
	// 배터리 없이 배터리 상자를 누르거나, 배터리를 안은 채 아이템을 누르면 아무 일도 없습니다
	if (const AGeneratorBatteryBox* Box = Cast<AGeneratorBatteryBox>(Target))
	{
		bool bActionable = false;
		Box->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	if (const AChurchAltarActor* Altar = Cast<AChurchAltarActor>(Target))
	{
		bool bActionable = false;
		Altar->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	// 보충 요청 단말기는 죽은 동료가 없거나 방 돈이 모자라 보이면 요청을 보내지 않습니다
	if (const AReviveTerminalActor* Terminal = Cast<AReviveTerminalActor>(Target))
	{
		bool bActionable = false;
		Terminal->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	// 키카드 발권기는 키카드가 준비됐을 때만 요청을 보냅니다
	if (const AKeycardDispenserActor* Dispenser = Cast<AKeycardDispenserActor>(Target))
	{
		bool bActionable = false;
		Dispenser->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	// 시작 리프트(판매 리프트 겸)는 움직이는 중이거나 팔 것이 없으면 요청을 보내지 않습니다
	if (const AStartLiftActor* StartLift = Cast<AStartLiftActor>(Target))
	{
		bool bActionable = false;
		StartLift->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	// 키카드 없이 카드 슬롯을 누르면 아무 일도 없습니다
	if (const AExitKeySlot* Slot = Cast<AExitKeySlot>(Target))
	{
		bool bActionable = false;
		Slot->GetPromptFor(this, bActionable);
		if (!bActionable) return;
	}
	if (Cast<AItemBase>(Target) && Inventory->IsHoldingHeavyItem()) return;

	// 호출은 내 캐릭터에서 하지만, 함수 본문은 서버에서 실행됩니다.
	// _Implementation을 직접 호출하지 않습니다.
	ServerRequestInteract(Target);
}

FText ADimhallowCharacter::GetInteractionPrompt() const
{
	if (IsOutOfPlay()) return FText::GetEmpty();
	const APlayerController* PC =
		Cast<APlayerController>(GetController());

	// 내 캐릭터가 아니거나 메뉴가 열려 있으면 표시하지 않습니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return FText::GetEmpty();
	}

	/** The repair panel already shows controls while repairing. */
	if (RepairGenerator) return FText::GetEmpty();
	// 로비에서 아이템을 쓰려고 누르면 잠깐 안내합니다
	if (LobbyUseRefusedTime >= 0.0 && GetWorld()->GetTimeSeconds() - LobbyUseRefusedTime < LobbyUseHintTime)
		return NSLOCTEXT("Interaction", "LobbyItemUse", "로비에서는 쓸 수 없습니다");
	if (const ADimhallowCharacter* Victim = FindClingedTeammate())
	{
		const AFaceClingerMonster* Mask = Cast<AFaceClingerMonster>(Victim->GetClingingMask());
		if (Mask && Mask->GetPuller() == this)
			return FText::Format(NSLOCTEXT("Interaction", "PullingMask", "가면 떼는 중 {0}%"), FText::AsNumber(FMath::RoundToInt(Mask->GetPullProgress() * 100.0f)));
		return NSLOCTEXT("Interaction", "PullMaskPrompt", "E 꾹: 가면 떼기");
	}
	if (CarriedTeammate) return NSLOCTEXT("Interaction", "PutDownTeammate", "E: 동료 내려놓기");
	if (const ADimhallowCharacter* Downed = FindCarryableTeammate())
	{
		const float Progress = CarryHoldTarget.Get() == Downed ? GetCarryHoldProgress() : -1.0f;
		if (Progress >= 0.0f)
			return FText::Format(NSLOCTEXT("Interaction", "LiftingTeammate", "동료 메는 중 {0}%"), FText::AsNumber(FMath::RoundToInt(Progress * 100.0f)));
		return NSLOCTEXT("Interaction", "LiftTeammatePrompt", "E 꾹: 동료 메기");
	}
	AActor* Target = FocusedInteractable.Get();
	// 발전기를 바라볼 때는 조준점 둘레 원이 "E 수리 시작"을 따로 보여 주므로, 겹치는 일반 안내("E: 발전기 수리")는 띄우지 않습니다.
	if (Cast<AGeneratorActor>(Target)) return FText::GetEmpty();
	// 배터리 상자: 배터리를 안고 있으면 "E: 배터리 넣기", 아니면 키 없이 "배터리가 없습니다"
	if (const AGeneratorBatteryBox* Box = Cast<AGeneratorBatteryBox>(Target))
	{
		bool bActionable = false;
		const FText BoxText = Box->GetPromptFor(this, bActionable);
		if (!bActionable) return BoxText;
		return FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), BoxText);
	}
	// 탈출구 카드 슬롯: 키카드를 들고 있으면 "E: 키카드 꽂기", 아니면 키 없이 "탈출구 키카드가 필요합니다"
	if (const AExitKeySlot* Slot = Cast<AExitKeySlot>(Target))
	{
		bool bActionable = false;
		const FText SlotText = Slot->GetPromptFor(this, bActionable);
		return bActionable ? FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), SlotText) : SlotText;
	}
	// 제단: 유골함을 들고 있을 때만 E가 붙고, 아니면 무엇이 필요한지와 남은 시간을 보여 줍니다
	if (const AChurchAltarActor* Altar = Cast<AChurchAltarActor>(Target))
	{
		bool bActionable = false;
		const FText AltarText = Altar->GetPromptFor(this, bActionable);
		return bActionable ? FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), AltarText) : AltarText;
	}
	// 의식 제단: 재물을 올리거나(E) 의식을 치를 수 있을 때(E 꾹) 키가 붙고, 의식 중이면 진행도만 보여 줍니다
	if (const ARitualAltarActor* RitualAltar = Cast<ARitualAltarActor>(Target))
	{
		bool bActionable = false;
		const FText AltarText = RitualAltar->GetPromptFor(this, bActionable);
		if (!bActionable) return AltarText;
		return RitualAltar->IsReadyForRitual()
			? FText::Format(NSLOCTEXT("Interaction", "HoldPrompt", "E 꾹: {0}"), AltarText)
			: FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), AltarText);
	}
	// 보충 요청 단말기: 부를 수 있을 때만 E가 붙고, 아니면 왜 안 되는지와 올라오기까지 남은 시간을 보여 줍니다
	if (const AReviveTerminalActor* Terminal = Cast<AReviveTerminalActor>(Target))
	{
		bool bActionable = false;
		const FText TerminalText = Terminal->GetPromptFor(this, bActionable);
		return bActionable ? FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), TerminalText) : TerminalText;
	}
	// 키카드 발권기: 키카드가 준비됐을 때만 E가 붙고, 아니면 남은 할당량을 보여 줍니다
	if (const AKeycardDispenserActor* Dispenser = Cast<AKeycardDispenserActor>(Target))
	{
		bool bActionable = false;
		const FText DispenserText = Dispenser->GetPromptFor(this, bActionable);
		return bActionable ? FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), DispenserText) : DispenserText;
	}
	// 시작 리프트: 발판에 올려놓거나 버튼으로 내려보낼 수 있을 때만 E가 붙고, 아니면 왜 안 되는지를 보여 줍니다
	if (const AStartLiftActor* StartLift = Cast<AStartLiftActor>(Target))
	{
		bool bActionable = false;
		const FText LiftText = StartLift->GetPromptFor(this, bActionable);
		return bActionable ? FText::Format(NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"), LiftText) : LiftText;
	}
	// 카트: 우클릭으로 민다는 것과, 지금 못 밀면 그 까닭을 보여 줍니다
	if (const AShoppingCartActor* Cart = Cast<AShoppingCartActor>(Target)) return Cart->GetPushPrompt(this);
	// 배터리를 안고 있는 동안은 다른 것을 주울 수 없습니다
	if (Cast<AItemBase>(Target) && Inventory->IsHoldingHeavyItem())
		return NSLOCTEXT("Interaction", "HandsFull", "두 팔이 차서 주울 수 없습니다");

	// 바라보는 대상이 없거나 파괴되었으면 빈 문구를 반환합니다.
	if (!IsValid(Target) ||
		!Target->GetClass()->ImplementsInterface(
			UInteractable::StaticClass()))
	{
		return FText::GetEmpty();
	}

	// 대상이 제공하는 "줍기", "열기" 같은 문구를 읽습니다.
	const FText ActionText =
		IInteractable::Execute_GetInteractionText(Target);

	if (ActionText.IsEmpty())
	{
		return FText::GetEmpty();
	}

	// 예: "줍기" → "E: 줍기"
	return FText::Format(
		NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"),
		ActionText
	);
}

void ADimhallowCharacter::InteractReleased()
{
	if (!IsLocallyControlled()) return;
	GiveUpHoldStart = -1.0;
	CarryHoldStart = -1.0;
	CarryHoldTarget.Reset();
	if (bCrankingWinch)
	{
		bCrankingWinch = false;
		ServerCrankWinch(nullptr);
	}
	if (bSearchingTrash)
	{
		bSearchingTrash = false;
		ServerSearchTrash(nullptr);
	}
	if (bChantingRitual)
	{
		bChantingRitual = false;
		ServerChantRitual(nullptr);
	}
	if (!bPullingMask) return;
	bPullingMask = false;
	ServerPullMask(nullptr);
}

ADimhallowCharacter* ADimhallowCharacter::FindClingedTeammate() const
{
	if (IsOutOfPlay() || ClingingMask) return nullptr;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || PC->IsLookInputIgnored()) return nullptr;
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	// 상호작용 거리 안에서 시선에 가장 가까운, 얼굴에 가면 괴물이 붙은 동료
	ADimhallowCharacter* Best = nullptr;
	float BestDot = 0.5f;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Other = *It;
		if (Other == this || !Other->GetClingingMask()) continue;
		const FVector ToHead = Other->GetPawnViewLocation() - ViewLocation;
		if (ToHead.Size() > InteractionDistance + 60.0f) continue;
		const float Dot = FVector::DotProduct(ToHead.GetSafeNormal(), ViewRotation.Vector());
		if (Dot > BestDot) { BestDot = Dot; Best = Other; }
	}
	return Best;
}

void ADimhallowCharacter::ServerPullMask_Implementation(ADimhallowCharacter* Victim)
{
	// 손을 떼면 붙잡고 있던 가면을 놓습니다
	if (!Victim)
	{
		for (TActorIterator<AFaceClingerMonster> It(GetWorld()); It; ++It) It->StopPullOnServer(this);
		return;
	}
	if (IsOutOfPlay() || Victim == this || !IsValid(Victim)) return;
	if (AFaceClingerMonster* Mask = Cast<AFaceClingerMonster>(Victim->GetClingingMask())) Mask->StartPullOnServer(this);
}

void ADimhallowCharacter::ServerCrankWinch_Implementation(AWellWinchActor* Winch)
{
	// 손을 떼면 돌리던 손잡이를 놓습니다
	if (!Winch)
	{
		for (TActorIterator<AWellWinchActor> It(GetWorld()); It; ++It) It->StopCrankOnServer(this);
		return;
	}
	if (IsOutOfPlay() || !IsValid(Winch)) return;
	Winch->StartCrankOnServer(this);
}

void ADimhallowCharacter::ServerSearchTrash_Implementation(ATrashPileActor* Trash)
{
	// 손을 떼면 뒤지던 것을 그만둡니다
	if (!Trash)
	{
		for (TActorIterator<ATrashPileActor> It(GetWorld()); It; ++It) It->StopSearchOnServer(this);
		return;
	}
	if (IsOutOfPlay() || !IsValid(Trash)) return;
	Trash->StartSearchOnServer(this);
}

void ADimhallowCharacter::ServerChantRitual_Implementation(ARitualAltarActor* Altar)
{
	// 손을 떼면 의식을 멈춥니다. 한 만큼은 제단에 남습니다
	if (!Altar)
	{
		for (TActorIterator<ARitualAltarActor> It(GetWorld()); It; ++It) It->StopChantOnServer(this);
		return;
	}
	if (IsOutOfPlay() || !IsValid(Altar)) return;
	Altar->StartChantOnServer(this);
}

void ADimhallowCharacter::StaggerBackOnServer(const FVector& From)
{
	// 가면이 뜯겨 나가는 반동으로, 떼어 준 사람 반대쪽으로 살짝 뛰듯 물러납니다
	LaunchAwayOnServer(From, MaskPulledStaggerSpeed, MaskPulledStaggerHop);
}

void ADimhallowCharacter::LaunchAwayOnServer(const FVector& From, float Speed, float Hop)
{
	if (!HasAuthority()) return;
	FVector Away = (GetActorLocation() - From).GetSafeNormal2D();
	if (Away.IsNearlyZero()) Away = -GetActorForwardVector();
	const FVector Launch = Away * Speed + FVector::UpVector * Hop;
	LaunchCharacter(Launch, true, true);
	// 내 캐릭터의 움직임은 내 컴퓨터가 앞서 계산하므로, 그쪽에서도 같은 반동을 줘야 위치가 되돌려지지 않습니다
	if (!IsLocallyControlled()) ClientStaggerBack(Launch);
}

void ADimhallowCharacter::ClientStaggerBack_Implementation(FVector Launch)
{
	LaunchCharacter(Launch, true, true);
}

void ADimhallowCharacter::SetClingingMaskOnServer(AActor* Mask)
{
	if (!HasAuthority() || ClingingMask == Mask) return;
	ClingingMask = Mask;
	if (Mask)
	{
		// 붙어 있는 동안은 천천히 걷기만 됩니다: 수리를 멈추고 쓰던 아이템을 내려놓고 인벤토리를 잠급니다
		StopRepairOnServer();
		if (AItemBase* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
		Inventory->SetLocked(true);
		// 두 손으로 가면을 쥐어뜯느라 든 것을 놓은 것처럼 보이므로 손전등도 끕니다
		for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
		{
			if (AFlashlightItem* Flashlight = Cast<AFlashlightItem>(Inventory->GetSlotItem(Slot))) Flashlight->SwitchOffOnServer();
		}
	}
	else if (!bDowned && !bDead && !Executor)
	{
		Inventory->SetLocked(false);
	}
	ForceNetUpdate();
}

void ADimhallowCharacter::ServerRequestInteract_Implementation(AActor* Target)
{
	ProcessInteractionRequest(Target);
}

bool ADimhallowCharacter::ProcessInteractionRequest(AActor* Target)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!HasAuthority() || IsOutOfPlay() || bDisconnectDropPending || IsActorBeingDestroyed() || !PC ||
		PC->GetPawn() != this || PC->IsLookInputIgnored()) return false;
	// 요청이 도착하기 전에 대상이 제거되었을 수도 있습니다.
	if (!IsValid(Target) || Target->IsActorBeingDestroyed())
	{
		UE_LOG(LogDimhallow, Warning,
			TEXT("[Interaction][Server] Rejected: invalid target"));
		return false;
	}

	// 서버에서 지원하는 대상만 허용합니다. 안내 인터페이스만 구현한 액터는 실행하지 않습니다.
	AItemBase* Item = Cast<AItemBase>(Target);

	AGeneratorActor* Generator = Cast<AGeneratorActor>(Target);
	AExitGateActor* Exit = Cast<AExitGateActor>(Target);
	AVendingMachineActor* Shop = Cast<AVendingMachineActor>(Target);
	AShopBoothActor* Booth = Cast<AShopBoothActor>(Target);
	AGeneratorBatteryBox* BatteryBox = Cast<AGeneratorBatteryBox>(Target);
	ALobbyLiftActor* LobbyLift = Cast<ALobbyLiftActor>(Target);
	ADoorActor* Door = Cast<ADoorActor>(Target);
	AChurchAltarActor* Altar = Cast<AChurchAltarActor>(Target);
	AExitKeySlot* KeySlot = Cast<AExitKeySlot>(Target);
	AUpgradeStationActor* UpgradeStation = Cast<AUpgradeStationActor>(Target);
	// 보충 요청 단말기는 시선과 거리, 방 돈을 직접 검사합니다
	if (AReviveTerminalActor* Terminal = Cast<AReviveTerminalActor>(Target)) return Terminal->HandleInteractionRequest(this);
	// 키카드 발권기도 시선과 거리를 직접 검사합니다
	if (AKeycardDispenserActor* Dispenser = Cast<AKeycardDispenserActor>(Target)) return Dispenser->HandleInteractionRequest(this);
	// 의식 제단도 시선과 거리를 직접 검사하고, 들고 있는 재물을 올립니다
	if (ARitualAltarActor* RitualAltar = Cast<ARitualAltarActor>(Target)) return RitualAltar->HandleInteractionRequest(this);
	// 시작 리프트에서도 팔 수 있습니다. 발판 위 물건이 선을 막으므로 겨누는 부위(버튼·발판)를 리프트가 직접 검사합니다
	if (AStartLiftActor* StartLift = Cast<AStartLiftActor>(Target)) return StartLift->HandleInteractionRequest(this);
	// 카트는 E가 아니라 우클릭으로 밉니다
	if (Cast<AShoppingCartActor>(Target)) return false;
	if (!IsValid(Item) && !IsValid(Generator) && !IsValid(Exit) && !IsValid(Shop)
		&& !IsValid(Booth) && !IsValid(BatteryBox) && !IsValid(LobbyLift) && !IsValid(Door) && !IsValid(Altar) && !IsValid(KeySlot) && !IsValid(UpgradeStation))
	{
		UE_LOG(LogDimhallow, Warning,
			TEXT("[Interaction][Server] Rejected: unsupported interactable"));
		return false;
	}

	// 리프트가 있는 탈출구는 리프트 위 버튼을 직접 검사합니다(출구 액터의 위치는 제어함이라 아래 검사가 맞지 않습니다).
	if (Exit && Exit->UsesLift()) return Exit->TryEscape(this);
	// 로비 리프트도 액터 위치가 아니라 버튼을 직접 검사합니다.
	if (LobbyLift) return LobbyLift->TryDepart(this);

	// 상점 창구도 중심이 벽 속에 있어 아래 검사가 맞지 않습니다. 겨누는 자리를 창구가 직접 찾습니다.
	if (Booth) return Booth->HandleInteractionRequest(this);

	if (Door) return Door->HandleInteractionRequest(this);

	// 강화 기계는 손에 든 아이템을 강화합니다. 거리는 기계가 직접 검사합니다
	if (UpgradeStation) return UpgradeStation->HandleInteractionRequest(this);

	// 클라이언트가 보내준 좌표를 사용하지 않습니다.
	// 서버에 있는 캐릭터의 눈 위치와 대상 위치로 검사합니다.
	const FVector Start = GetPawnViewLocation();
	// 제단은 액터 위치가 바닥이라 몸통 가운데를 봅니다
	const FVector End = Target->GetActorLocation() + (Altar ? FVector(0, 0, 110) : FVector::ZeroVector);

	FCollisionQueryParams QueryParams;

	// 검사하는 캐릭터 자신의 몸은 제외합니다.
	// 아이템은 제외하면 안 됩니다. 아이템에 닿는지 확인해야 합니다.
	QueryParams.AddIgnoredActor(this);

	FHitResult Hit;

	bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Start,
		End,
		ECC_Visibility,
		QueryParams
	);
	// 겨눌 때와 같이 시체는 뚫고 봅니다
	for (int32 Try = 0; Try < 4 && bHit && IsMonsterCorpse(Hit.GetActor()); ++Try)
	{
		QueryParams.AddIgnoredActor(Hit.GetActor());
		bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams);
	}

	// 선이 가장 먼저 맞힌 물체가 요청한 대상이어야 합니다.
	// 벽이나 다른 물체가 먼저 맞으면 상호작용을 거부합니다.
	if (!bHit || Hit.GetActor() != Target)
	{
		UE_LOG(LogDimhallow, Warning,
			TEXT("[Interaction][Server] Rejected: target not reachable / Target: %s / Hit: %s"),
			*GetNameSafe(Target), *GetNameSafe(Hit.GetActor()));
		return false;
	}

	// 아이템 중심이 아니라 실제 충돌 표면까지의 거리를 계산합니다.
	const float Distance = FVector::Distance(Start, Hit.ImpactPoint);

	if (Distance > InteractionDistance)
	{
		UE_LOG(LogDimhallow, Warning,
			TEXT("[Interaction][Server] Rejected: too far (%.1f cm)"),
			Distance);
		return false;
	}

	// 발전기는 인벤토리에 넣지 않습니다. 같은 검사 뒤 서버 발전기 처리로 분기합니다.
	if (Generator) return Generator->HandleInteractionRequest(this);
	if (BatteryBox) return BatteryBox->GetGenerator() && BatteryBox->GetGenerator()->InstallBattery(this);
	if (KeySlot) return KeySlot->GetExit() && KeySlot->GetExit()->InsertKeycard(this);
	if (Exit) return Exit->TryEscape(this);
	if (Shop) return Shop->TryPurchase(this);
	if (Altar) return Altar->PlaceRelicOnServer(this);

	// 아이템 액터는 제거하지 않고 숨긴 채 인벤토리에 보관합니다.
	const int32 Slot = Inventory->TryAddItem(Item);
	if (Slot == INDEX_NONE) return false;

	UE_LOG(LogDimhallow, Log, TEXT("[Interaction][Server] Picked up: %s / Slot: %d"),
		*Item->GetName(), Slot + 1);
	return true;
}

bool ADimhallowCharacter::CanDropItems() const
{
	// 기절한 동안에도 아이템을 버릴 수 있습니다. 탈출했거나 죽었거나 괴물에게 잡혀 있으면 안 됩니다.
	return !bEscaped && !bDead && !Executor && !bDisconnectDropPending && ARoundState::IsPlaying(GetWorld());
}

void ADimhallowCharacter::DropItemInput()
{
	// 어깨에 멘 동료는 G로도 앞에 내려놓습니다
	if (CarriedTeammate && IsLocallyControlled())
	{
		ServerSetCarriedTeammate(nullptr);
		return;
	}
	if (!CanDropItems() || IsKnockedDown()) return;
	// 바로 버리지 않고 뗄 때 결정합니다. 짧게 누르면 지금처럼 통째로 버리고, 길게 누르면 탄 수를 고릅니다
	bDropKeyHeld = true;
	DropKeyDownTime = FPlatformTime::Seconds();
	bChoosingShells = false;
	ShellDropCount = 1;
}

void ADimhallowCharacter::DropItemReleased()
{
	if (!bDropKeyHeld) return;
	bDropKeyHeld = false;
	if (bChoosingShells)
	{
		EndChoosingShells();
		if (ShellDropCount > 0 && CanDropItems()) Inventory->RequestDropShells(ShellDropCount);
		return;
	}
	if (CanDropItems()) Inventory->RequestDropSelected();
}

void ADimhallowCharacter::BeginChoosingShells()
{
	if (bChoosingShells) return;
	bChoosingShells = true;
	ShellDropCount = FMath::Clamp(ShellDropCount, 1, FMath::Max(1, Inventory->GetDroppableShells()));
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!ShellDropWidget && PC) ShellDropWidget = CreateWidget<UShellDropWidget>(PC, UShellDropWidget::StaticClass());
	if (ShellDropWidget && !ShellDropWidget->IsInViewport()) ShellDropWidget->AddToViewport(20);
}

void ADimhallowCharacter::EndChoosingShells()
{
	bChoosingShells = false;
	if (ShellDropWidget) ShellDropWidget->RemoveFromParent();
}

bool ADimhallowCharacter::AdjustShellDrop(int32 Step)
{
	const int32 Held = Inventory->GetDroppableShells();
	if (!bDropKeyHeld || Held <= 0) return false;
	BeginChoosingShells();
	ShellDropCount = FMath::Clamp(ShellDropCount + Step, 0, Held);
	return true;
}

bool ADimhallowCharacter::CanUseItemInput() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	// 두 손으로 동료의 가면을 떼는 동안은 아이템을 쓰지 않습니다.
	return IsLocallyControlled() && PC && !PC->IsLookInputIgnored() && !IsOutOfPlay() && !PulledMask.IsValid();
}

void ADimhallowCharacter::UseItemPressed()
{
	// 탈출했거나 죽은 플레이어는 좌클릭으로 관전 대상을 바꿉니다.
	if (bEscaped || bDead)
	{
		if (IsLocallyControlled()) CycleSpectateTarget(1);
		return;
	}

	// 발전기 수리 중에는 손이 묶여 있으므로 아이템을 사용하지 않습니다.
	AItemBase* Item = Inventory->GetEquippedItem();
	// 기절해 있으면 손에 든 구급상자를 자신에게만 쓸 수 있습니다
	if (bDowned)
	{
		if (Item && Item->CanUseWhileDowned() && CanReviveSelf()) Item->RequestStartUse();
		return;
	}
	// 로비에서는 아이템을 쓰지 않습니다(들고 다니기만 합니다). 맨손 주먹질은 됩니다
	if (Item && CanUseItemInput() && !RepairGenerator && !IsKnockedDown() && IsInLobbyLevel()) LobbyUseRefusedTime = GetWorld()->GetTimeSeconds();
	else if (Item && CanUseItemInput() && !RepairGenerator && !IsKnockedDown()) Item->RequestStartUse();
	// 맨손이면 주먹을 뻗습니다. 괴물에게는 소용없고 동료만 맞습니다. 바닥 아이템 잡기는 우클릭이고, 잡고 있는 동안은 주먹이 나가지 않습니다
	else if (!Item && CanUseItemInput() && !RepairGenerator && !IsKnockedDown() && PunchAnimation && !bGrabInputHeld && !IsGrabbing()) ServerPunch();
}

bool ADimhallowCharacter::CanGrabFocusedItem() const
{
	const AItemBase* FloorItem = Cast<AItemBase>(FocusedInteractable.Get());
	return FloorItem && FloorItem->CanBeGrabbed() && !Inventory->IsHoldingHeavyItem()
		&& CanUseItemInput() && !RepairGenerator && !IsKnockedDown();
}

AShoppingCartActor* ADimhallowCharacter::GetPushableFocusedCart() const
{
	AShoppingCartActor* Cart = Cast<AShoppingCartActor>(FocusedInteractable.Get());
	return Cart && Cart->CanBePushed() && !Inventory->IsHoldingHeavyItem() && CanUseItemInput() && !RepairGenerator && !IsKnockedDown()
		? Cart : nullptr;
}

void ADimhallowCharacter::GrabPressed()
{
	if (!IsLocallyControlled()) return;
	// 카트를 보고 우클릭하면 손잡이를 잡고, 누르고 있는 동안 앞에 두고 밉니다
	if (AShoppingCartActor* Cart = GetPushableFocusedCart())
	{
		bGrabInputHeld = true;
		RememberSlotForGrab();
		ServerStartPushCart(Cart);
		return;
	}
	// 바닥 아이템을 보고 우클릭하면 잡아서, 누르고 있는 동안 끌고 다닙니다
	if (!CanGrabFocusedItem()) return;
	bGrabInputHeld = true;
	RememberSlotForGrab();
	ServerStartGrab(Cast<AItemBase>(FocusedInteractable.Get()));
}

void ADimhallowCharacter::ServerStartPushCart_Implementation(AShoppingCartActor* Cart)
{
	StopGrabOnServer();
	if (!IsValid(Cart) || Inventory->IsHoldingHeavyItem() || IsOutOfPlay() || IsKnockedDown() || RepairGenerator) return;
	if (!Cart->StartPush(this)) return;
	PutAwayForGrabOnServer();
	PushingCart = Cart;
}

void ADimhallowCharacter::UpdateCartPushOnServer(float DeltaSeconds)
{
	// 손에 다른 것을 들었거나, 쓰러지거나, 수리를 시작하거나, 카트가 벽에 걸려 따라오지 못하면 놓칩니다
	if (!IsValid(PushingCart) || PushingCart->GetPushedBy() != this || Inventory->GetEquippedItem()
		|| IsOutOfPlay() || IsKnockedDown() || RepairGenerator || !PushingCart->UpdatePush(DeltaSeconds))
	{
		StopGrabOnServer();
	}
}

float ADimhallowCharacter::GetCartPushMoveSpeed() const
{
	return PushingCart && !bDowned ? PushingCart->GetPushMoveSpeed() : -1.0f;
}

void ADimhallowCharacter::GrabReleased()
{
	// 잡고 있던 아이템을 놓습니다. 끌던 속도 그대로 조금 날아갑니다
	if (!bGrabInputHeld || !IsLocallyControlled()) return;
	bGrabInputHeld = false;
	ServerStopGrab();
	GrabReleasedTime = GetWorld()->GetTimeSeconds();
	UpdateRedrawAfterGrab();
}

void ADimhallowCharacter::RememberSlotForGrab()
{
	// 놓자마자 다시 잡아 아직 꺼내지 못했으면, 처음에 들고 있던 칸을 그대로 기억합니다
	if (!Inventory->GetEquippedItem()) return;
	for (int32 Slot = 0; Slot < 16; ++Slot)
		if (Inventory->IsSlotSelected(Slot)) GrabPutAwaySlot = Slot;
}

void ADimhallowCharacter::UpdateRedrawAfterGrab()
{
	if (GrabPutAwaySlot == INDEX_NONE || bGrabInputHeld) return;
	// 쓰러져 있거나 기절한 동안 꺼내면 숨겨 둔 팔 옆에 물건만 떠 보이므로, 일어난 뒤에 꺼냅니다
	if (IsKnockedDown() || bDowned)
	{
		GrabReleasedTime = GetWorld()->GetTimeSeconds();
		return;
	}
	if (!Inventory->GetEquippedItem())
	{
		Inventory->RequestSelectSlot(GrabPutAwaySlot);
		GrabPutAwaySlot = INDEX_NONE;
	}
	// 톡 눌렀다 떼면 서버가 넣은 것이 조금 뒤에 보입니다. 서버가 거절했거나 다른 것을 꺼냈으면 그만둡니다
	else if (GetWorld()->GetTimeSeconds() - GrabReleasedTime > 1.0) GrabPutAwaySlot = INDEX_NONE;
}

void ADimhallowCharacter::PutAwayForGrabOnServer()
{
	// 빈손이면 고른 빈 칸을 그대로 둡니다
	AItemBase* Item = Inventory->GetEquippedItem();
	if (!Item) return;
	Item->CancelUseOnServer();
	Inventory->HolsterOnServer();
}

void ADimhallowCharacter::ServerStartGrab_Implementation(AItemBase* Item)
{
	StopGrabOnServer();
	if (!IsValid(Item) || !Item->CanBeGrabbed() || Item->GetGrabbedBy() || Inventory->IsHoldingHeavyItem()
		|| IsOutOfPlay() || IsKnockedDown() || RepairGenerator || Item->GetItemMassKg() > FMath::Max(GrabMaxMassKg, GrabDragMaxMassKg)) return;
	FVector Eyes;
	FRotator View;
	GetActorEyesViewPoint(Eyes, View);
	UStaticMeshComponent* Body = Item->GetFloorBody();
	const FVector Centre = Body->Bounds.Origin;
	// 손이 닿는 거리에 있어야 잡습니다(시선 검사보다 조금 여유를 둡니다)
	const float Distance = FVector::Dist(Eyes, Centre);
	if (Distance > InteractionDistance + 60.0f) return;
	PutAwayForGrabOnServer();
	GrabTooFarTime = 0.0f;
	// 들어 올리기엔 무거운 것(두 팔로 안는 것 포함)은 손잡이 없이 바닥을 따라 끕니다. 끄는 동안 걸음이 느려집니다
	if (IsDraggedAlongGround(Item))
	{
		Body->WakeRigidBody();
		GrabbedItem = Item;
		Item->SetGrabbedBy(this);
		UE_LOG(LogDimhallow, Log, TEXT("[Grab][Server] %s drags %s along the ground (%.1f kg)"), *GetName(), *Item->GetName(), Item->GetItemMassKg());
		return;
	}
	GrabHoldDistance = FMath::Clamp(Distance, GrabMinHoldDistance, GrabMaxHoldDistance);
	// 잡은 순간의 방향을 기억해, 몸을 돌리면 아이템도 같이 돕니다
	const FQuat Facing = FRotator(0.0f, View.Yaw, 0.0f).Quaternion();
	GrabTurnFromFacing = Facing.Inverse() * Body->GetComponentQuat();
	// 무거울수록 손을 늦게 따라옵니다
	const float Share = FMath::Clamp(GrabLightMassKg / FMath::Max(Item->GetItemMassKg(), 0.01f), GrabHeavyFollowShare, 1.0f);
	GrabHandle->InterpolationSpeed = GrabFollowSpeed * Share;
	GrabHandle->GrabComponentAtLocationWithRotation(Body, NAME_None, Centre, Body->GetComponentRotation());
	Body->WakeRigidBody();
	GrabbedItem = Item;
	Item->SetGrabbedBy(this);
	UE_LOG(LogDimhallow, Log, TEXT("[Grab][Server] %s grabbed %s (%.1f kg)"), *GetName(), *Item->GetName(), Item->GetItemMassKg());
}

void ADimhallowCharacter::ServerStopGrab_Implementation()
{
	StopGrabOnServer();
}

void ADimhallowCharacter::StopGrabOnServer()
{
	if (GrabHandle && GrabHandle->GetGrabbedComponent()) GrabHandle->ReleaseComponent();
	if (GrabbedItem && GrabbedItem->GetGrabbedBy() == this) GrabbedItem->SetGrabbedBy(nullptr);
	GrabbedItem = nullptr;
	if (PushingCart && PushingCart->GetPushedBy() == this) PushingCart->StopPush();
	PushingCart = nullptr;
}

bool ADimhallowCharacter::IsDraggedAlongGround(const AItemBase* Item) const
{
	return Item && (Item->IsHeavyCarry() || Item->GetItemMassKg() > GrabMaxMassKg);
}

float ADimhallowCharacter::GetGrabDragMoveSpeed() const
{
	if (!GrabbedItem || bDowned || !IsDraggedAlongGround(GrabbedItem)) return -1.0f;
	// 무거울수록 느립니다. 들어 올릴 수 있는 무게 바로 위가 가장 빠르고, 끌 수 있는 가장 무거운 것이 가장 느립니다
	const float Heaviness = FMath::GetRangePct(GrabMaxMassKg, FMath::Max(GrabDragMaxMassKg, GrabMaxMassKg + 1.0f), GrabbedItem->GetItemMassKg());
	return FMath::Lerp(GrabDragMoveSpeedLight, GrabDragMoveSpeedHeavy, FMath::Clamp(Heaviness, 0.0f, 1.0f));
}

void ADimhallowCharacter::UpdateGrabOnServer(float DeltaSeconds)
{
	const bool bDragged = IsValid(GrabbedItem) && IsDraggedAlongGround(GrabbedItem);
	// 누가 집어 갔거나, 리프트에 실렸거나, 손에 다른 것을 들었거나, 쓰러지면 놓칩니다
	if (!IsValid(GrabbedItem) || !GrabbedItem->CanBeGrabbed() || GrabbedItem->GetGrabbedBy() != this || Inventory->GetEquippedItem()
		|| IsOutOfPlay() || IsKnockedDown() || RepairGenerator || (!bDragged && GrabHandle->GetGrabbedComponent() != GrabbedItem->GetFloorBody()))
	{
		StopGrabOnServer();
		return;
	}
	if (bDragged)
	{
		if (!UpdateHeavyDragOnServer(DeltaSeconds)) StopGrabOnServer();
		return;
	}
	FVector Eyes;
	FRotator View;
	GetActorEyesViewPoint(Eyes, View);
	const FVector Target = Eyes + View.Vector() * GrabHoldDistance;
	// 손잡이는 목표를 조금씩 늦게 따라가서, 달리면 그만큼 뒤처집니다(속도 ÷ 따라가는 빠르기). 그만큼 앞을 잡아 뒤처짐을 메웁니다
	const FVector Velocity = GetVelocity();
	const FVector Lead = (Velocity / FMath::Max(GrabHandle->InterpolationSpeed, 0.1f)).GetClampedToMaxSize(GrabMaxLead);
	// 벽 뒤에 걸려 손을 따라오지 못하면 놓칩니다. 움직이는 만큼 여유를 더 주고, 잠깐 벗어난 것으로는 놓치지 않습니다
	const float Allowed = GrabBreakDistance + Velocity.Size() * GrabBreakSpeedSlack;
	GrabTooFarTime = FVector::Dist(GrabbedItem->GetFloorBody()->Bounds.Origin, Target) > Allowed ? GrabTooFarTime + DeltaSeconds : 0.0f;
	if (GrabTooFarTime > GrabBreakGraceTime)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Grab][Server] %s slipped out of %s's hand"), *GrabbedItem->GetName(), *GetName());
		StopGrabOnServer();
		return;
	}
	const FQuat Facing = FRotator(0.0f, View.Yaw, 0.0f).Quaternion();
	GrabHandle->SetTargetLocationAndRotation(Target + Lead, (Facing * GrabTurnFromFacing).Rotator());
}

bool ADimhallowCharacter::UpdateHeavyDragOnServer(float DeltaSeconds)
{
	UStaticMeshComponent* Body = GrabbedItem->GetFloorBody();
	FVector Eyes;
	FRotator View;
	GetActorEyesViewPoint(Eyes, View);
	// 발 앞 바닥의 한 점으로 수평으로만 끕니다. 높이는 중력과 땅에 맡겨 비탈을 따라 미끄러집니다
	const FVector Forward = FRotator(0.0f, View.Yaw, 0.0f).Vector();
	const FVector Target = GetActorLocation() + Forward * GrabDragDistance;
	const FVector Centre = Body->Bounds.Origin;
	const FVector Off = FVector(Target.X - Centre.X, Target.Y - Centre.Y, 0.0f);
	const FVector Walk = GetVelocity() * FVector(1.0f, 1.0f, 0.0f);
	// 돌부리에 걸려 따라오지 못하면 놓칩니다
	const float Allowed = GrabDragBreakDistance + Walk.Size() * GrabBreakSpeedSlack;
	GrabTooFarTime = Off.Size() > Allowed ? GrabTooFarTime + DeltaSeconds : 0.0f;
	if (GrabTooFarTime > GrabBreakGraceTime) return false;
	if (DeltaSeconds <= 0.0f) return true;
	// 떨어진 만큼 빠르게 가려 하되 걷는 속도를 조금만 넘게 하고, 밀어 주는 힘에는 한계가 있어 땅의 마찰이 그만큼 깎습니다
	const float Cap = FMath::Max(GetGrabDragMoveSpeed(), 0.0f) + 60.0f;
	const FVector Wanted = (Off * GrabDragPull + Walk).GetClampedToMaxSize(Cap);
	const FVector Moving = Body->GetPhysicsLinearVelocity() * FVector(1.0f, 1.0f, 0.0f);
	const FVector Accel = ((Wanted - Moving) * 8.0f).GetClampedToMaxSize(GrabDragMaxAccel);
	Body->AddForce(Accel, NAME_None, true);
	Body->WakeRigidBody();
	return true;
}

void ADimhallowCharacter::UseItemReleased()
{
	// 메뉴가 열렸더라도 뗀 입력은 보내서 오르골 같은 유지형 사용이 계속되지 않게 합니다.
	AItemBase* Item = Inventory->GetEquippedItem();
	if (Item && IsLocallyControlled()) Item->RequestStopUse();
}

void ADimhallowCharacter::ReloadItemInput()
{
	AItemBase* Item = Inventory->GetEquippedItem();
	if (Item && CanUseItemInput() && !RepairGenerator && !IsInLobbyLevel()) Item->RequestReload();
}

bool ADimhallowCharacter::DropInventoryOnDisconnect()
{
	// 탈출에 성공한 소지품은 월드에 다시 떨어뜨리지 않습니다.
	if (bEscaped) return true;
	StopRepairOnServer();
	UWorld* World = GetWorld();
	// 방장 종료/맵 이동은 월드 자체가 사라지는 과정입니다. 사라질 월드에는 생성하지 않습니다.
	if (!HasAuthority() || !World || World->bIsTearingDown || !World->NextURL.IsEmpty() || World->IsInSeamlessTravel()) return true;
	if (!bDisconnectDropPending)
	{
		bDisconnectDropPending = true;
		DisconnectDropRetrySeconds = 1.0f;
		Inventory->SetLocked(true);
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		// 재시도 중인 폰은 플레이어처럼 보이거나 길을 막지 않습니다.
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		SetLifeSpan(0.0f);
		ForceNetUpdate();
	}
	const bool bFinished = Inventory->DropAllItems();
	if (!bFinished)
		UE_LOG(LogDimhallow, Warning, TEXT("[Inventory][Disconnect] %s retaining unplaced slots for retry"), *GetName());
	return bFinished;
}

void ADimhallowCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADimhallowCharacter, bEscaped);
	DOREPLIFETIME(ADimhallowCharacter, bDowned);
	DOREPLIFETIME(ADimhallowCharacter, KnockDownCount);
	DOREPLIFETIME(ADimhallowCharacter, KnockDownYaw);
	DOREPLIFETIME(ADimhallowCharacter, PunchCount);
	DOREPLIFETIME(ADimhallowCharacter, CarriedTeammate);
	DOREPLIFETIME(ADimhallowCharacter, ShoulderCarrier);
	DOREPLIFETIME(ADimhallowCharacter, PushingCart);
	DOREPLIFETIME(ADimhallowCharacter, GrabbedItem);
	DOREPLIFETIME(ADimhallowCharacter, bReadingMap);
	DOREPLIFETIME(ADimhallowCharacter, bDead);
	DOREPLIFETIME(ADimhallowCharacter, DownedServerTime);
	DOREPLIFETIME(ADimhallowCharacter, Executor);
	DOREPLIFETIME_CONDITION(ADimhallowCharacter, ReplicatedViewRotation, COND_SkipOwner);
	DOREPLIFETIME(ADimhallowCharacter, ClingingMask);
	DOREPLIFETIME_CONDITION(ADimhallowCharacter, RepairGenerator, COND_OwnerOnly);
	DOREPLIFETIME(ADimhallowCharacter, RepairPoseGenerator);
	DOREPLIFETIME_CONDITION(ADimhallowCharacter, RepairHeadYaw, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ADimhallowCharacter, SkillCheck, COND_OwnerOnly);
}

void ADimhallowCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Inventory->OnInventoryChanged.AddDynamic(this, &ADimhallowCharacter::HandleInventoryChanged);
	// 체력은 공포 캐릭터에만 있으므로 찾아서 연결합니다.
	if (UHealthComponent* Health = FindComponentByClass<UHealthComponent>())
		Health->OnDeath.AddDynamic(this, &ADimhallowCharacter::HandleHealthDepleted);
	// 기절 시 카메라를 내렸다가 되돌릴 기준 위치입니다. 블루프린트에서 바꾼 값까지 반영됩니다.
	CameraBaseRelativeLocation = FirstPersonCameraComponent->GetRelativeLocation();
}

void ADimhallowCharacter::HandleInventoryChanged()
{
	RefreshLocalHeldItem();
}

// 기존 위젯 블루프린트가 캐릭터에서 읽으므로 컴포넌트 함수로 전달합니다.
FText ADimhallowCharacter::GetInventorySlotText(int32 SlotIndex) const
{
	return Inventory->GetSlotText(SlotIndex);
}

FText ADimhallowCharacter::GetInventorySlotItemLabel(int32 SlotIndex) const
{
	return Inventory->GetSlotItemLabel(SlotIndex);
}

UTexture2D* ADimhallowCharacter::GetInventorySlotIcon(int32 SlotIndex) const
{
	return Inventory->GetSlotIcon(SlotIndex);
}

bool ADimhallowCharacter::IsInventorySlotSelected(int32 SlotIndex) const
{
	return Inventory->IsSlotSelected(SlotIndex);
}

void ADimhallowCharacter::SelectFirstSlot() { SelectInventorySlot(0); }
void ADimhallowCharacter::SelectSecondSlot() { SelectInventorySlot(1); }
void ADimhallowCharacter::SelectThirdSlot() { SelectInventorySlot(2); }
void ADimhallowCharacter::SelectFourthSlot() { SelectInventorySlot(3); }
// X: 인벤토리가 가득 차 있어도 든 것을 넣고 맨손이 됩니다. 숫자키나 휠로 다시 꺼냅니다
void ADimhallowCharacter::HolsterInput() { SelectInventorySlot(INDEX_NONE); }
// 휠을 아래로 굴리면 다음 칸, 위로 굴리면 이전 칸이며 양 끝에서 반대편으로 넘어갑니다.
// G를 누르고 있는 동안 휠은 슬롯 대신 버릴 탄 수를 바꿉니다(위로 늘리고 아래로 줄임)
void ADimhallowCharacter::SelectNextSlot() { if (!IsKnockedDown() && !AdjustShellDrop(-1)) Inventory->RequestCycleSlot(1); }
void ADimhallowCharacter::SelectPreviousSlot() { if (!IsKnockedDown() && !AdjustShellDrop(1)) Inventory->RequestCycleSlot(-1); }

void ADimhallowCharacter::SelectInventorySlot(int32 SlotIndex)
{
	// 쓰러져 있는 동안 바꾸면 숨겨 둔 팔 옆에 새로 꺼낸 물건만 떠 보이므로, 일어난 뒤에 바꿀 수 있습니다
	if (IsKnockedDown()) return;
	// 숫자 키는 누를 때마다 그 칸을 들고 넣기를 오갑니다. X(맨손)는 언제나 넣기만 합니다
	if (SlotIndex == INDEX_NONE) Inventory->RequestSelectSlot(INDEX_NONE);
	else Inventory->RequestToggleSlot(SlotIndex);
}

void ADimhallowCharacter::RefreshLocalHeldItem()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 인벤토리 수신 순서와 무관하게 서버가 확정한 장착 종류만 사용합니다.
	const AItemBase* EquippedItem = Inventory->GetEquippedItem();
	// 괴물에게 잡혀 있거나 가면이 얼굴에 붙어 있는 동안은 손에 아무것도 들지 않은 것으로 보입니다.
	const TSubclassOf<AItemBase> EquippedItemClass = EquippedItem && !Executor && !ClingingMask ? EquippedItem->GetClass() : nullptr;
	// 1인칭 손의 아이템은 이 캐릭터의 시점으로 볼 때만 보입니다(OnlyOwnerSee). 관전하는 사람도 그 시점으로 보므로 모든 컴퓨터에서 채웁니다.
	RefreshHeldMesh(LocalHeldMesh, LocalHeldPartMesh, LocalHeldPartBase, LocalHeldPart2Mesh, LocalHeldPart2Base, FirstPersonMesh, HeldItemSocket, HeldItemOffset,
		EquippedItemClass, DisplayedItemClass, true);
	// 소유자 화면에서는 OwnerNoSee로 숨기고 다른 플레이어에게는 3인칭 몸에 표시합니다.
	RefreshHeldMesh(ThirdPersonHeldMesh, ThirdPersonHeldPartMesh, ThirdPersonHeldPartBase, ThirdPersonHeldPart2Mesh, ThirdPersonHeldPart2Base, GetMesh(), ThirdPersonHeldItemSocket,
		ThirdPersonHeldItemOffset, EquippedItemClass, ThirdPersonDisplayedItemClass, false);
}

double ADimhallowCharacter::GetRepairClock() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

AGeneratorActor* ADimhallowCharacter::GetDisplayGenerator() const
{
	return RepairGenerator ? RepairGenerator.Get() : Cast<AGeneratorActor>(FocusedInteractable.Get());
}

void ADimhallowCharacter::BeginRepairOnServer(AGeneratorActor* Generator)
{
	if (!HasAuthority() || !IsValid(Generator) || bDisconnectDropPending) return;
	RepairGenerator = Generator;
	RepairPoseGenerator = Generator;
	// 비어 있는 수리 자리 중 가장 가까운 곳으로 붙어 헤드 테두리를 바라봅니다. 네 자리가 다 차 있으면 선 자리에서 발전기를 향합니다.
	int32 Best = INDEX_NONE;
	float BestDist = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Generator->GetRepairSpotCount(); ++Index)
	{
		const FVector SpotLocation = Generator->GetRepairSpotAt(Index).GetLocation();
		bool bTaken = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const ADimhallowCharacter* Other = It->Get() ? Cast<ADimhallowCharacter>(It->Get()->GetPawn()) : nullptr;
			if (Other && Other != this && Other->RepairPoseGenerator == Generator
				&& FVector::Dist2D(Other->GetActorLocation(), SpotLocation) < 60.0f) bTaken = true;
		}
		const float Dist = FVector::Dist2D(GetActorLocation(), SpotLocation);
		if (!bTaken && Dist < BestDist)
		{
			Best = Index;
			BestDist = Dist;
		}
	}
	FVector Where = GetActorLocation();
	FRotator Facing = (Generator->GetActorLocation() - Where).Rotation();
	if (Best != INDEX_NONE)
	{
		// 발전기 반대편에서 눌러도 몸이 발전기에 걸리지 않게 순간 이동합니다. 그 자리가 막혀 있으면 가까운 빈자리로 옮겨집니다.
		const FTransform Spot = Generator->GetRepairSpotAt(Best);
		Where = FVector(Spot.GetLocation().X, Spot.GetLocation().Y, GetActorLocation().Z);
		TeleportTo(Where, FRotator(0.0f, Spot.Rotator().Yaw, 0.0f));
		Where = GetActorLocation();
		Facing = Spot.Rotator();
	}
	// 몸은 내가 잡을 테두리 쪽을 정면으로 봅니다. 수리하는 동안 몸은 이 방향에 고정되고 고개만 돌아갑니다
	FVector HandLeft, HandRight, IntoHead, AlongRim;
	Generator->GetRepairHandTargetsFrom(Where, HandLeft, HandRight, IntoHead, AlongRim);
	const FVector ToHands = ((HandLeft + HandRight) * 0.5f - Where).GetSafeNormal2D();
	if (!ToHands.IsNearlyZero()) Facing = ToHands.Rotation();
	GetCharacterMovement()->StopMovementImmediately();
	Facing = FRotator(-25.0f, Facing.Yaw, 0.0f);
	SetActorRotation(FRotator(0.0f, Facing.Yaw, 0.0f));
	if (AController* PC = GetController()) PC->SetControlRotation(Facing);
	if (!IsLocallyControlled()) ClientFaceRepairSpot(Where, Facing);
	else SetRepairViewCentre(Facing.Yaw);
	SkillCheck.bActive = false;
	SkillCheck.Result = 0;
	NextSkillCheckTime = GetRepairClock() + FMath::FRandRange(2.0f, 4.0f);
	ForceNetUpdate();
}

void ADimhallowCharacter::ClearRepairOnServer()
{
	if (!HasAuthority()) return;
	RepairGenerator = nullptr;
	RepairPoseGenerator = nullptr;
	SkillCheck.bActive = false;
	ForceNetUpdate();
}

void ADimhallowCharacter::StopRepairOnServer()
{
	if (!HasAuthority()) return;
	if (RepairGenerator) RepairGenerator->StopRepair(this);
	else ClearRepairOnServer();
}

void ADimhallowCharacter::CancelRepair() { if (IsLocallyControlled()) ServerStopRepair(); }

void ADimhallowCharacter::ClientFaceRepairSpot_Implementation(FVector Location, FRotator Facing)
{
	SetActorLocation(Location);
	SetActorRotation(FRotator(0.0f, Facing.Yaw, 0.0f));
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* PC = GetController()) PC->SetControlRotation(Facing);
	SetRepairViewCentre(Facing.Yaw);
}

void ADimhallowCharacter::SetRepairViewCentre(float Yaw)
{
	// 시야 제한은 수리 자리에 붙은 뒤의 방향을 기준으로 합니다. 버튼을 누른 자리나 발전기 원점 기준이면 한쪽으로 더 돌아갔습니다
	RepairViewYaw = Yaw;
	bRepairViewYawKnown = true;
	bRepairViewLimited = false;
}

float ADimhallowCharacter::GetRepairHeadYaw() const
{
	// 몸은 수리 방향에 고정되어 있으니, 시선이 몸에서 돌아간 만큼이 고개를 돌린 만큼입니다
	if (const AController* Own = GetController())
		return FMath::Clamp(FRotator::NormalizeAxis(Own->GetControlRotation().Yaw - GetActorRotation().Yaw), -RepairHeadMaxYaw, RepairHeadMaxYaw);
	return RepairHeadYaw;
}

bool ADimhallowCharacter::DebugStartRepair(AGeneratorActor* Generator)
{
	return HasAuthority() && IsValid(Generator) && Generator->HandleInteractionRequest(this);
}

void ADimhallowCharacter::UpdateRepairPose(float DeltaSeconds)
{
	const bool bPosing = RepairPoseGenerator && !IsDowned() && !HasEscaped();
	RepairPoseAlpha = FMath::FInterpConstantTo(RepairPoseAlpha, bPosing ? 1.0f : 0.0f, DeltaSeconds, RepairPoseBlendSpeed);
	// 수리하는 동안 몸은 헤드를 향한 채 두고, 시선을 돌리면 고개만 돌아갑니다. 몸이 따라 돌면 손은 발전기에 남은 채 팔이 꼬였습니다
	if (bPosing != bRepairLocksYaw)
	{
		bRepairLocksYaw = bPosing;
		if (bPosing)
		{
			bYawBeforeRepair = bUseControllerRotationYaw;
			bUseControllerRotationYaw = false;
		}
		else if (!bDead && !bSpectating)
		{
			bUseControllerRotationYaw = bYawBeforeRepair;
		}
	}
	// 다른 사람 화면의 몸이 고개를 돌릴 수 있게, 서버가 시선이 몸에서 돌아간 만큼을 나눠 줍니다
	if (HasAuthority()) RepairHeadYaw = bPosing ? GetRepairHeadYaw() : 0.0f;
	// 손이 발전기나 동료 얼굴의 가면에 가 있는 동안 들고 있던 아이템은 숨깁니다.
	const bool bHide = RepairPoseAlpha > 0.0f || MaskPullAlpha > 0.0f;
	if (bHide != bRepairHidesItem)
	{
		bRepairHidesItem = bHide;
		ApplyDebugOrbitVisibility();
	}
	// 실패하면 내 화면이 움찔 들렸다가 돌아옵니다. 들린 만큼 다시 내려 시선은 제자리입니다.
	if (!IsLocallyControlled() || !GetController()) return;
	const double Fail = RepairPoseGenerator ? RepairPoseGenerator->GetLastFailTime() : -1.0;
	if (Fail >= 0.0 && Fail != RepairFlinchSeen && GetWorld()->GetTimeSeconds() - Fail < RepairFlinchTime) RepairFlinchSeen = Fail;
	const float Since = RepairFlinchSeen >= 0.0 ? static_cast<float>(GetWorld()->GetTimeSeconds() - RepairFlinchSeen) : 100.0f;
	const float Kick = Since < RepairFlinchTime ? RepairFlinchKick * FMath::Sin(PI * Since / RepairFlinchTime) : 0.0f;
	if (!FMath::IsNearlyEqual(Kick, RepairKickApplied))
	{
		FRotator View = GetController()->GetControlRotation();
		View.Pitch += Kick - RepairKickApplied;
		GetController()->SetControlRotation(View);
		RepairKickApplied = Kick;
	}
}

void ADimhallowCharacter::ApplyRepairArms(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha)
{
	const int32 Head = PoseMesh->GetBoneIndex(TEXT("head"));
	if (!RepairPoseGenerator || !PoseMesh->GetComponentSpaceTransforms().IsValidIndex(Head)) return;
	// 두 손을 엔진 헤드 테두리 위에 올립니다. 손 자리는 눈에서 시선 방향 기준으로 잡아, 고개를 돌려도 손은 발전기에 남습니다.
	const FVector EyeOffset = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetRelativeLocation() : FVector::ZeroVector;
	const FVector Eye = PoseMesh->GetComponentSpaceTransforms()[Head].TransformPosition(EyeOffset);
	auto FromEyes = [&](const FVector& World) { return Look.UnrotateVector(PoseMesh->GetComponentTransform().InverseTransformPosition(World) - Eye); };
	// 손 자리는 내가 선 쪽 테두리에서 잡습니다. 수리 자리를 다른 사람이 쓰고 있어 옆에서 고쳐도 두 손이 테두리를 따라 벌어집니다.
	FVector WorldLeft, WorldRight, IntoHead, AlongRim;
	RepairPoseGenerator->GetRepairHandTargetsFrom(GetActorLocation(), WorldLeft, WorldRight, IntoHead, AlongRim);
	const float Time = GetWorld()->GetTimeSeconds();
	const double Fail = RepairPoseGenerator->GetLastFailTime();
	const float SinceFail = Fail >= 0.0 ? static_cast<float>(Time - Fail) : 100.0f;
	const float Flinch = SinceFail < RepairFlinchTime ? FMath::Sin(PI * FMath::Min(1.0f, SinceFail / (RepairFlinchTime * 0.5f)) * 0.5f)
		* (1.0f - FMath::SmoothStep(0.5f, 1.0f, SinceFail / RepairFlinchTime)) : 0.0f;
	const FVector EyeOffsetForArms = EyeOffset;
	// 1인칭 팔은 다른 시야각으로 그려져 실제 자리보다 화면 가장자리 쪽에 보입니다.
	// 손이 화면에서 발전기 위에 보이도록, 시선에서 벗어난 만큼을 그 비율로 줄인 자리로 손을 보냅니다.
	const bool bFirstPersonArms = PoseMesh == FirstPersonMesh && FirstPersonCameraComponent;
	const FTransform View = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetComponentTransform() : FTransform::Identity;
	const float Spread = bFirstPersonArms && FirstPersonCameraComponent->bEnableFirstPersonFieldOfView
		? FMath::Tan(FMath::DegreesToRadians(FirstPersonCameraComponent->FieldOfView * 0.5f))
			/ FMath::Tan(FMath::DegreesToRadians(FirstPersonCameraComponent->FirstPersonFieldOfView * 0.5f)) : 1.0f;
	auto ToFirstPersonSpace = [&](const FVector& World)
	{
		FVector Local = View.InverseTransformPositionNoScale(World);
		Local.Y /= Spread;
		Local.Z /= Spread;
		return View.TransformPositionNoScale(Local);
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		// 두 손이 번갈아 일합니다. 한 손이 헤드 안으로 들어가 렌치를 돌리듯 손목을 비트는 동안, 다른 손은 테두리를 붙잡고 있습니다.
		const float Cycle = FMath::Fmod(Time / FMath::Max(RepairWorkCycle, 0.5f) + (bLeft ? 0.5f : 0.0f), 1.0f);
		// 한 손이 반 주기 동안 일합니다: 헤드 안으로 들어가고, 비틀고, 다시 테두리로 나옵니다
		const float Work = Cycle < 0.5f ? FMath::SmoothStep(0.0f, 0.1f, Cycle) * (1.0f - FMath::SmoothStep(0.4f, 0.5f, Cycle)) : 0.0f;
		const FVector Rim = bLeft ? WorldLeft : WorldRight;
		// 손을 넣을 때마다 엔진을 따라 다른 자리(다른 로커암)를 만집니다. 붙잡은 손도 테두리를 따라 천천히 옮겨 다닙니다.
		static const float Spots[] = { -1.0f, 0.55f, -0.25f, 1.0f, -0.7f, 0.3f };
		const int32 Turn = FMath::FloorToInt(Time / FMath::Max(RepairWorkCycle, 0.5f) + (bLeft ? 0.5f : 0.0f));
		const float Slide = Spots[(Turn * 2 + (bLeft ? 1 : 0)) % UE_ARRAY_COUNT(Spots)] * RepairSlide * Work;
		const float Sway = FMath::Sin(Time * 0.37f * UE_TWO_PI + (bLeft ? 1.7f : 0.0f)) * RepairSway;
		const FVector Inside = Rim + (IntoHead * RepairReachIn - FVector::UpVector * RepairReachDown) * Work
			+ AlongRim * (Slide + Sway);
		FVector Hand = FromEyes(bFirstPersonArms ? ToFirstPersonSpace(Inside) : Inside);
		// 붙잡은 손은 조금씩 고쳐 잡고, 일하는 손은 비틀 때마다 살짝 밀었다 당깁니다.
		const float Phase = Time * RepairRubRate * UE_TWO_PI + (bLeft ? PI : 0.0f);
		Hand += FVector(FMath::Sin(Phase) * RepairHandRub * (1.0f - Work), 0.0f, FMath::Max(0.0f, FMath::Cos(Phase)) * RepairHandRub * 0.6f * (1.0f - Work));
		// 팔이 앞뒤로도 조금씩 오갑니다.
		Hand += FVector(FMath::Sin(Time * RepairPushPullRate * UE_TWO_PI + (bLeft ? 2.1f : 0.0f)) * RepairPushPull, 0.0f, 0.0f);
		// 1인칭에서는 손을 몸 쪽으로 조금 당겨 팔꿈치가 살짝 굽게 합니다.
		if (bFirstPersonArms) Hand.X -= RepairArmPullBack;
		Hand += FVector(-RepairFlinchPull, 0.0f, RepairFlinchPull * 0.35f) * Flinch;
		PlayerBodyPose::FArmSettings Arm;
		Arm.bLeft = bLeft;
		Arm.EyeOffset = EyeOffsetForArms;
		Arm.HandOffset = Hand;
		Arm.ElbowHint = bLeft ? RepairElbowHintLeft : RepairElbowHintRight;
		// 손은 어깨에서 손으로 가는 팔뚝 방향을 그대로 이어, 손목이 꺾이지 않게 합니다. 손끝만 살짝 내려 발전기를 짚습니다.
		const FVector Shoulder(RepairShoulderOffset.X, bLeft ? -RepairShoulderOffset.Y : RepairShoulderOffset.Y, RepairShoulderOffset.Z);
		const FVector Reach = Hand - Shoulder;
		const FRotator Along(FMath::RadiansToDegrees(FMath::Atan2(Reach.Z, Reach.Size2D())) - RepairWristDrop,
			FMath::RadiansToDegrees(FMath::Atan2(Reach.Y, Reach.X)), 0.0f);
		Arm.HandRotation = Along.Quaternion() * (bLeft ? RepairHandRotationLeft : RepairHandRotationRight).Quaternion();
		// 일하는 손은 폈다 주먹을 쥐었다 하고, 붙잡은 손은 꽉 쥐었다 살짝 풀었다 합니다.
		const float Grip = 0.5f + 0.5f * FMath::Sin(Time * RepairGripRate * UE_TWO_PI + (bLeft ? 1.3f : 0.0f));
		const float HoldGrip = FMath::Lerp(0.55f, 0.85f, Grip);
		const float Curl = FMath::Lerp(RepairFingerOpen, RepairFingerClosed, FMath::Lerp(HoldGrip, Grip, Work));
		Arm.FingerCurl = Curl;
		Arm.ThumbCurl = Curl * 0.5f;
		Arm.MaxStretch = bFirstPersonArms ? 1.15f : 1.25f;
		PlayerBodyPose::ApplyArm(PoseMesh, Look, Arm, Alpha);
	}
}
void ADimhallowCharacter::ServerStopRepair_Implementation() { StopRepairOnServer(); }

void ADimhallowCharacter::TickRepairOnServer()
{
	if (!HasAuthority() || !RepairGenerator) return;
	const double Now = GetRepairClock();
	if (SkillCheck.bActive)
	{
		// 최대 250ms의 패킷 도착 여유를 둡니다. 실제 판정 구간 자체를 늘리지는 않습니다.
		if (Now > SkillCheck.StartTime + SkillCheck.Duration + 0.25) ResolveSkillCheck(3);
	}
	else if (Now >= NextSkillCheckTime)
	{
		++SkillCheck.Id;
		SkillCheck.bActive = true;
		SkillCheck.Result = 0;
		SkillCheck.StartTime = Now + 0.75; // 클라이언트가 UI를 받을 준비 시간
		SkillCheck.GoodStart = FMath::FRandRange(0.45f, 0.72f);
		ForceNetUpdate();
	}
}

void ADimhallowCharacter::ServerSubmitSkillCheck_Implementation(int32 CheckId, double InputServerTime)
{
	if (!RepairGenerator || !SkillCheck.bActive || CheckId != SkillCheck.Id) return;
	if (!RepairGenerator->CanRepair(this)) { StopRepairOnServer(); return; }
	const double Now = GetRepairClock();
	// 성공 여부는 받지 않습니다. 체크 ID와 입력 시각만 받아 서버가 구간을 판정합니다.
	// 시각 조작 범위는 서버가 아는 왕복 핑의 절반+50ms, 최대 200ms로 제한합니다.
	const APlayerState* State = GetPlayerState();
	const double Allowance = FMath::Clamp(State ? State->GetPingInMilliseconds() * 0.0005 + 0.05 : 0.05, 0.05, 0.20);
	if (!FMath::IsFinite(InputServerTime) || InputServerTime > Now + 0.05 || InputServerTime < Now - 0.25 ||
		Now > SkillCheck.StartTime + SkillCheck.Duration + 0.25) { ResolveSkillCheck(3); return; }
	const double EffectiveTime = FMath::Clamp(InputServerTime, Now - Allowance, Now);
	const double Phase = (EffectiveTime - SkillCheck.StartTime) / SkillCheck.Duration;
	const double End = SkillCheck.GoodStart + SkillCheck.GoodWidth;
	const int32 Result = Phase >= SkillCheck.GoodStart && Phase <= End
		? (Phase >= End - SkillCheck.GreatWidth ? 2 : 1) : 3;
	ResolveSkillCheck(Result);
}

void ADimhallowCharacter::ResolveSkillCheck(int32 Result)
{
	if (!HasAuthority() || !RepairGenerator || !SkillCheck.bActive) return;
	SkillCheck.bActive = false; // 보너스 처리 전에 닫아 중복 입력/재전송을 막습니다.
	SkillCheck.Result = Result;
	NextSkillCheckTime = GetRepairClock() + FMath::FRandRange(3.0f, 6.0f);
	RepairGenerator->ApplySkillResult(Result);
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Generator][Skill] %s check=%d result=%d"), *GetName(), SkillCheck.Id, Result);
}

void ADimhallowCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetMesh()) GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(BodyHoldPoseHandle);
	if (FirstPersonMesh) FirstPersonMesh->UnregisterOnBoneTransformsFinalizedDelegate(ArmsHoldPoseHandle);
	StopRepairOnServer();
	// 메고 있던 동료는 내려놓고, 나를 메던 동료는 빈손으로 돌려놓습니다
	if (HasAuthority())
	{
		SetCarriedTeammateOnServer(nullptr);
		if (IsValid(ShoulderCarrier) && ShoulderCarrier->CarriedTeammate == this) ShoulderCarrier->SetCarriedTeammateOnServer(nullptr);
	}
	SetFocusedInteractable(nullptr);
	// the darkness belongs to the player's screen, not this body, so it would stay up after the body is gone
	if (DownedDarkness)
	{
		DownedDarkness->RemoveFromParent();
		DownedDarkness = nullptr;
	}
	Super::EndPlay(Reason);
}

bool ADimhallowCharacter::IsShowingOwnBody() const
{
	const APlayerController* ViewPC = Cast<APlayerController>(GetController());
	// 관전 카메라로 끌려가는 걸 볼 때도 내 화면에는 내 3인칭 몸이 보입니다. 이때 뷰 타깃은 여전히 나 자신이라
	// 아래 조건으로는 걸리지 않으므로 따로 봅니다
	return bDebugOrbit || bSpectating || (ViewPC && ViewPC->IsLocalController() && ViewPC->GetViewTarget() != this);
}

bool ADimhallowCharacter::IsViewedInFirstPersonHere() const
{
	if (IsLocallyControlled()) return true;
	// 죽거나 탈출해 이 캐릭터를 관전하는 사람의 화면도 이 캐릭터의 1인칭 카메라로 봅니다
	return GetFirstPersonViewer() != nullptr;
}

APlayerController* ADimhallowCharacter::GetFirstPersonViewer() const
{
	if (GetNetMode() == NM_DedicatedServer) return nullptr;
	APlayerController* LocalPC = GEngine ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	if (!LocalPC) return nullptr;
	// 내 캐릭터는 시점 대상이 아직 정해지기 전(접속 직후)에도 내 화면으로 칩니다
	if (LocalPC->GetPawn() == this && !LocalPC->GetViewTarget()) return LocalPC;
	return LocalPC->GetViewTarget() == this ? LocalPC : nullptr;
}

void ADimhallowCharacter::OnFirstPersonViewerChanged()
{
	// 화면에만 보이던 것들(괴물 얼굴 빛, 끌려가는 관전 카메라)을 지금 보는 사람 기준으로 다시 맞춥니다.
	// 피·붉어짐·어둠 같은 화면 효과는 매 틱 보는 사람을 다시 찾으므로 따로 할 일이 없습니다
	bSpectatedViewKnown = false;
	if (!IsLocallyControlled())
	{
		// 처형 화면은 새로 보는 사람 기준으로 처음부터 다시 맞춥니다(암전이 필요하면 다시 어두워짐)
		bExecutionBlackout = false;
		bExecutionLookSnapped = false;
		bViewHeadAxisTaken = false;
	}
	if (AMonsterBase* Monster = Cast<AMonsterBase>(Executor)) Monster->SetExecuteFaceLight(GetFirstPersonViewer() != nullptr);
	if (!IsLocallyControlled()) SetSpectatingCaptor(IsSpectatingCaptor() && GetFirstPersonViewer() != nullptr);
}

void ADimhallowCharacter::SendViewRotation()
{
	if (!IsLocallyControlled() || !GetController()) return;
	const FRotator View = GetController()->GetControlRotation();
	if (HasAuthority())
	{
		// 호스트는 바로 복제 값에 씁니다
		ReplicatedViewRotation = View;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastViewSendTime < 1.0f / FMath::Max(SpectateViewSendRate, 1.0f) || View.Equals(LastSentViewRotation, 0.2f)) return;
	LastViewSendTime = Now;
	LastSentViewRotation = View;
	ServerSetViewRotation(View);
}

void ADimhallowCharacter::ServerSetViewRotation_Implementation(FRotator View)
{
	ReplicatedViewRotation = View;
}

void ADimhallowCharacter::ApplyBodyPose(USkeletalMeshComponent* PoseMesh)
{
	// 1인칭 팔은 몸 자세를 복사해 옵니다. 내 몸까지 고치면 복사 시점에 따라 두 번 적용돼 떨리므로, 화면에 보이는 쪽만 고칩니다.
	// 둘러보기 카메라를 켜면 내 화면에서도 3인칭 몸 자세를 그립니다.
	// 내 카메라가 내 몸이 아닌 곳(관전 카메라 등)을 보고 있으면 내 화면에도 3인칭 몸이 보이므로 그쪽 자세를 그립니다.
	// 관전 카메라로 끌려가는 걸 볼 때도 내 화면에 내 3인칭 몸이 보이므로, 그쪽 자세를 그려야 합니다.
	// 빠뜨리면 어깨에 걸린 몸이 선 자세 그대로 그려져 공중에 떠 보입니다
	const bool bSeeingOwnBody = IsShowingOwnBody();
	const bool bShownMesh = bSeeingOwnBody ? PoseMesh == GetMesh() : (PoseMesh == FirstPersonMesh) == IsViewedInFirstPersonHere();
	if (!bShownMesh) return;
	// 가면이 얼굴에 붙어 있으면 3인칭 몸의 상체는 다른 자세가 다 끝난 뒤 얼굴을 쥐어뜯는 모션으로 덮습니다. 아래 어느 return으로 나가도 적용됩니다
	// 공포심 이상한 모션(춤·뒤틀림)은 3인칭 몸에만, 다른 자세가 다 끝난 뒤 덮습니다. 내 화면에선 3인칭 몸이 안 보이니 본인은 모릅니다
	// 아이템을 쓰는 상체 모션(쇠지렛대 휘두르기)도 3인칭 몸에만 덮습니다. 공포심 모션·가면이 그 위를 다시 덮습니다
	ON_SCOPE_EXIT { if (PoseMesh == GetMesh()) { ApplyUseAnimationPose(PoseMesh); if (FearSymptoms) FearSymptoms->ApplyStrangeMotion(PoseMesh); ApplyPunchPose(PoseMesh, false); ApplyMaskClawPose(PoseMesh); ApplyKnockDownPose(PoseMesh); } };
	// 맨손 주먹질은 내 화면의 1인칭 팔에도 팔만 덮습니다
	ON_SCOPE_EXIT { if (PoseMesh == FirstPersonMesh) ApplyPunchPose(PoseMesh, true); };
	// 메시와 액터는 같이 돌아가므로, 좌우 회전은 빼고 위아래 시선만 메시 기준으로 바꿉니다. 회전할 때 손이 늦게 따라오지 않습니다.
	const FQuat MeshToActor = PoseMesh->GetComponentQuat().Inverse() * GetActorQuat();
	// 둘러보기 카메라로 볼 때는 카메라가 아니라 원래 시선 방향을 씁니다.
	// 괴물에게 잡혀 있는 동안은 시선만 괴물을 따라가고 몸은 허리를 젖히지 않습니다. 젖히면 머리가 뒤로 빠져 괴물 목이 늘어납니다.
	// 관전하는 사람 화면의 팔은 카메라와 같은 시선(전해 받은 시선)을 따라야 손이 화면 안에서 흔들리지 않습니다
	const bool bSpectatedView = !IsLocallyControlled() && bSpectatedViewKnown && PoseMesh == FirstPersonMesh;
	const float Pitch = Executor ? 0.0f : FRotator::NormalizeAxis(bDebugOrbit && GetController() ? GetControlRotation().Pitch
		: bSpectatedView ? SpectatedViewRotation.Pitch : GetBaseAimRotation().Pitch);
	const FQuat Look = MeshToActor * FRotator(Pitch, 0.0f, 0.0f).Quaternion();

	// 사슴 뿔처럼 몸이 들려 걸려 있으면, 다른 사람 화면의 몸은 배를 축으로 접힌 채 팔다리가 축 늘어집니다. 손에 든 자세는 쓰지 않습니다.
	if (const AMonsterBase* Hanger = Cast<AMonsterBase>(Executor); Hanger && Hanger->HangsVictim())
	{
		if (PoseMesh == GetMesh()) PlayerBodyPose::HangLimp(PoseMesh, GetActorQuat(), Hanger->GetVictimHangSettings(), Hanger->GetVictimHangAlpha(), Hanger->GetExecuteTime());
		return;
	}
	// 동료 어깨에 메여 있으면 납치범에게 메인 것처럼 배를 축으로 접혀 머리와 팔이 동료 등 뒤로 늘어집니다
	if (ShoulderCarrier)
	{
		if (PoseMesh == GetMesh())
		{
			PlayerBodyPose::FHangSettings Hang;
			Hang.FoldAngle = ShoulderCarrier->CarriedFoldAngle;
			Hang.HeadDrop = ShoulderCarrier->CarriedHeadDrop;
			Hang.SwingAngle = ShoulderCarrier->CarriedSwingAngle;
			Hang.SwingRate = ShoulderCarrier->CarriedSwingRate;
			Hang.LegTrail = ShoulderCarrier->CarriedLegTrail;
			PlayerBodyPose::HangLimp(PoseMesh, GetActorQuat(), Hang, 1.0f, GetWorld()->GetTimeSeconds());
		}
		return;
	}

	// 기어가는 동안에는 모션 자세를 그대로 둡니다. 허리 굽히기나 가슴 정면 맞추기가 엎드린 자세를 비틀기 때문입니다.
	if (bPlayingCrawl) return;

	// 3인칭 몸은 위아래를 볼 때 허리를 굽혀서 봅니다. 팔은 가슴을 따라가 앞을 겨눈 모양 그대로 함께 기울어집니다.
	if (PoseMesh == GetMesh())
	{
		// 옆이나 뒤로 걸을 때 애니메이션이 상체까지 돌리면 팔이 몸 안쪽으로 말려 들어옵니다. 상체는 늘 정면을 보고 다리만 돌게 합니다.
		PlayerBodyPose::KeepChestForward(PoseMesh, LookBendSpineBones.Num() > 0 ? LookBendSpineBones.Last() : NAME_None, LookBendSpineBones);
		// 걷기 애니메이션은 몸이 돌 때 고개를 반대로 돌려 두므로, 머리도 목에서 정면으로 맞춥니다.
		PlayerBodyPose::KeepChestForward(PoseMesh, TEXT("head"), { TEXT("neck_01"), TEXT("neck_02") });
		// 가면을 잡아당길 때는 몸을 뒤로 젖힙니다.
		const float Lean = RepairLean * RepairPoseAlpha - MaskPullLean;
		const FQuat Bend = MeshToActor * FRotator(FMath::Clamp(Pitch - Lean, -LookBendMaxPitch, LookBendMaxPitch), 0.0f, 0.0f).Quaternion() * MeshToActor.Inverse();
		PlayerBodyPose::BendSpine(PoseMesh, Bend, LookBendSpineBones);
	}

	// 동료나 드럼통·재물을 어깨에 메고 있으면 메는 모션이 상체(1인칭은 두 팔)를 덮고, 손에 드는 자세는 쓰지 않습니다
	if (ShoulderCarryAlpha > 0.0f)
	{
		ApplyShoulderCarryPose(PoseMesh);
		return;
	}

	// 동료 얼굴의 가면을 떼는 동안은 두 손이 가면 가장자리를 쥡니다.
	if (MaskPullAlpha > 0.0f)
	{
		ApplyMaskPullArms(PoseMesh, Look, MaskPullAlpha);
		return;
	}

	// 수리하는 동안은 두 손이 발전기에 가 있습니다.
	if (RepairPoseAlpha > 0.0f && RepairPoseGenerator)
	{
		ApplyRepairArms(PoseMesh, Look, RepairPoseAlpha);
		// 몸은 헤드를 향해 고정되어 있으니, 다른 사람 화면에서는 시선을 돌린 만큼 목과 머리만 돌아갑니다
		if (PoseMesh == GetMesh())
		{
			const float HeadYaw = GetRepairHeadYaw() * RepairPoseAlpha;
			if (!FMath::IsNearlyZero(HeadYaw))
				PlayerBodyPose::BendSpine(PoseMesh, MeshToActor * FRotator(0.0f, HeadYaw, 0.0f).Quaternion() * MeshToActor.Inverse(),
					{ TEXT("neck_01"), TEXT("neck_02"), TEXT("head") });
		}
		return;
	}

	// 맨손으로 달릴 때 1인칭 두 팔이 화면 가운데로 모여 앞을 가리지 않게, 어깨부터 바깥으로 조금 벌립니다. 걸을 때와 3인칭 몸은 그대로입니다
	if (PoseMesh == FirstPersonMesh && HoldPoseAlpha < 1.0f)
	{
		const float Run = FMath::SmoothStep(BareHandSpreadStartSpeed, FMath::Max(BareHandSpreadFullSpeed, BareHandSpreadStartSpeed + 1.0f), static_cast<float>(GetVelocity().Size2D()))
			* (1.0f - HoldPoseAlpha);
		if (Run > 0.0f)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				// 오른팔은 오른쪽(+Y)으로, 왼팔은 왼쪽으로: 위에서 보아 바깥으로 돌리고, 앞에서 보아 몸 바깥으로 기울입니다
				const float Sign = Side == 0 ? 1.0f : -1.0f;
				const FQuat Out = MeshToActor * FRotator(0.0f, Sign * BareHandRunSpreadYaw * Run, Sign * BareHandRunSpreadRoll * Run).Quaternion() * MeshToActor.Inverse();
				PlayerBodyPose::BendSpine(PoseMesh, Out, { Side == 0 ? FName(TEXT("upperarm_r")) : FName(TEXT("upperarm_l")) });
			}
		}
	}

	// 아이템을 끌거나 카트를 미는 동안은 오른손을 앞으로 뻗어 잡고 있습니다
	if (GrabPoseAlpha > 0.0f) ApplyGrabArm(PoseMesh, Look, GrabPoseAlpha);

	if (HoldPoseAlpha <= 0.0f) return;
	// 카메라는 1인칭 팔의 머리뼈에 붙어 있고, 몸 메시도 같은 뼈대라 같은 눈 위치를 씁니다.
	const FVector EyeOffset = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetRelativeLocation() : FVector::ZeroVector;
	PlayerBodyPose::FArmSettings Right;
	Right.EyeOffset = EyeOffset;
	// 손을 아이템에 맞게 돌릴 때는 손바닥 가운데를 축으로 돌려, 아이템이 화면에서 같은 자리에 있게 합니다.
	const AItemBase* HeldDefaults = ThirdPersonDisplayedItemClass ? ThirdPersonDisplayedItemClass->GetDefaultObject<AItemBase>() : nullptr;
	const FQuat Turn = GetHeldHandTurn(ThirdPersonDisplayedItemClass);
	const FVector Palm = FMath::Lerp(HeldItemGripOffset, TwoHandGripOffset, TwoHandAlpha);
	Right.HandOffset = FMath::Lerp(HeldHandOffset, TwoHandRightOffset, TwoHandAlpha) + Palm - Turn.RotateVector(Palm);
	if (HeldDefaults) Right.HandOffset += HeldDefaults->GetHandShift() * (1.0f - TwoHandAlpha);
	Right.ElbowHint = HeldElbowHint;
	Right.HandRotation = Turn * HeldHandRotation.Quaternion();
	// 얇은 물건은 더 감싸 쥐고 넓은 물건은 덜 쥡니다.
	Right.FingerCurl = HeldDefaults ? HeldDefaults->GetHandFingerCurl() : HeldFingerCurl;
	Right.ThumbCurl = HeldDefaults ? HeldDefaults->GetHandThumbCurl() : HeldThumbCurl;
	Right.FingerSpread = HeldDefaults ? HeldDefaults->GetHandFingerSpread() : 0.0f;
	if (HeldDefaults) Right.EachFingerJointCurl = &HeldDefaults->GetHandFingerJointCurls();
	if (HeldDefaults) Right.ThumbRootRotation = HeldDefaults->GetHandThumbRotation().Quaternion();
	// 장전하는 동안 총을 들어 올렸다가, 총열이 열려 있는 동안 약실이 눈을 향하게 숙이고, 튕겨 올려 닫습니다.
	const bool bReloading = ReloadProgress >= 0.0f;
	if (bReloading)
	{
		const float GunPitch = ReloadGunPitch(ReloadProgress, ReloadLiftPitch, ReloadOpenPitch, ReloadCloseKick);
		Right.HandRotation = FRotator(GunPitch, 0.0f, 0.0f).Quaternion() * Right.HandRotation;
		Right.HandOffset += ReloadGunShift * ReloadBarrelOpen(ReloadProgress);
	}
	// 화면에 고정된 아이템은 그 자리에 두고, 손이 아이템의 손잡이를 찾아갑니다.
	if (HeldDefaults && HeldDefaults->IsFixedInView())
	{
		// 큰 물건은 아주 아래를 보면 따라 내려가지 않고 그 자리에 있습니다. 따라가면 몸 쪽으로 돌아 들어와 가슴에 박힙니다
		const FTransform Hand = HeldDefaults->GetHandInItem() * HeldDefaults->GetHeldViewTransformAt(Pitch);
		Right.HandOffset = Hand.GetLocation();
		Right.HandRotation = Hand.GetRotation();
		if (bReloading)
		{
			const float ViewGunPitch = ReloadGunPitch(ReloadProgress, ReloadLiftPitch, ReloadOpenPitch, ReloadCloseKick);
			Right.HandRotation = FRotator(ViewGunPitch, 0.0f, 0.0f).Quaternion() * Right.HandRotation;
			Right.HandOffset += ReloadGunShift * ReloadBarrelOpen(ReloadProgress);
		}
	}
	// 아이템에 잡는 동작이 있으면 그 동작의 손 자리, 손목 각도, 손가락 모양을 씁니다. 팔은 어깨에 붙은 채 IK로 따라갑니다.
	if (HoldPoseItemClass != ThirdPersonDisplayedItemClass) BuildHoldPose(ThirdPersonDisplayedItemClass);
	const FTransform Aim = GetHoldPoseAim(HeldDefaults);
	if (bHasHoldPose)
	{
		const FTransform Hand = HoldPoseRight.Hand * Aim;
		Right.HandOffset = Hand.GetLocation();
		Right.HandRotation = Hand.GetRotation();
		Right.ElbowHint = Aim.TransformPosition(HoldPoseRight.Elbow);
		Right.FingerPose = &HoldPoseRight.Fingers;
		if (bReloading)
		{
			const float PoseGunPitch = ReloadGunPitch(ReloadProgress, ReloadLiftPitch, ReloadOpenPitch, ReloadCloseKick);
			Right.HandRotation = FRotator(PoseGunPitch, 0.0f, 0.0f).Quaternion() * Right.HandRotation;
			Right.HandOffset += ReloadGunShift * ReloadBarrelOpen(ReloadProgress);
		}
	}
	// 쏠 때 총이 손목을 축으로 위로 들리며 뒤로 밀렸다가 천천히 돌아옵니다.
	const float SinceRecoil = static_cast<float>(GetWorld()->GetTimeSeconds() - LastRecoilTime);
	const float Recoil = SinceRecoil < RecoilRiseTime ? FMath::Sin(SinceRecoil / RecoilRiseTime * HALF_PI)
		: 1.0f - FMath::SmoothStep(0.0f, 1.0f, (SinceRecoil - RecoilRiseTime) / RecoilRecoverTime);
	if (Recoil > 0.0f)
	{
		Right.HandRotation = FRotator(RecoilPitch * Recoil, 0.0f, 0.0f).Quaternion() * Right.HandRotation;
		Right.HandOffset += FVector(-RecoilKickBack, 0.0f, RecoilKickBack * 0.3f) * Recoil;
	}
	// 아이템을 쓰는 동안의 손 동작: 진정제는 입에 털어 넣고, 붕대는 빙글빙글 감습니다
	if (const AItemBase* InUse = Inventory ? Inventory->GetEquippedItem() : nullptr)
	{
		FVector UseShift = FVector::ZeroVector;
		FRotator UseTilt = FRotator::ZeroRotator;
		const bool bUseOnBody = PoseMesh == GetMesh();
		if (bUseOnBody ? InUse->GetThirdPersonUseHandMotion(UseShift, UseTilt) : InUse->GetUseHandMotion(UseShift, UseTilt))
		{
			Right.HandRotation = UseTilt.Quaternion() * Right.HandRotation;
			Right.HandOffset += UseShift;
		}
	}
	// 1인칭 팔은 화면에 맞춰 작게 그려지므로, 같은 손 자리를 3인칭 몸에 쓰면 팔이 앞으로 쭉 뻗습니다. 3인칭은 몸 가까이 낮게 둡니다.
	const bool bThirdPerson = PoseMesh == GetMesh();
	// 1인칭 화면에서만 손과 아이템을 함께 돌리고 옮깁니다(긴 쇠지렛대를 화면 아래에서 세워 들기 등). 아이템은 손뼈에 붙어 있어 손을 따라 돕니다
	if (!bThirdPerson && HeldDefaults && TwoHandAlpha < 1.0f)
	{
		const float Alpha = 1.0f - TwoHandAlpha;
		Right.HandRotation = FQuat::Slerp(FQuat::Identity, HeldDefaults->GetFirstPersonHandTurn().Quaternion(), Alpha) * Right.HandRotation;
		Right.HandOffset += HeldDefaults->GetFirstPersonHandShift() * Alpha;
	}
	auto ToThirdPerson = [this](const FVector& FromEyes) { return FromEyes * ThirdPersonHoldScale + ThirdPersonHoldShift; };
	if (bThirdPerson)
	{
		// 화면에 고정된 양손 아이템(배터리)은 아이템 자리를 몸 쪽으로 줄이고, 손은 아이템에서 같은 거리에 둡니다. 손만 줄이면 큰 아이템이 한쪽으로 쏠립니다
		if (HeldDefaults && HeldDefaults->IsFixedInView() && HeldDefaults->IsHeldWithBothHands())
		{
			const FVector ItemCentre = HeldDefaults->GetHeldViewTransformAt(Pitch).GetLocation();
			Right.HandOffset = ToThirdPerson(ItemCentre) + (Right.HandOffset - ItemCentre);
		}
		else Right.HandOffset = ToThirdPerson(Right.HandOffset);
		Right.ElbowHint = ToThirdPerson(Right.ElbowHint);
	}
	// 1인칭 팔은 아이템을 드는 동안 어깨까지 머리에 붙여, 달리거나 점프해도 팔이 들썩이지 않게 합니다
	Right.bLockShoulder = !bThirdPerson;
	PlayerBodyPose::ApplyArm(PoseMesh, Look, Right, HoldPoseAlpha);
	// 한 손으로 드는 샷건은 장전할 때만 왼손이 나와 탄을 넣고 돌아갑니다. 총열은 저절로 열리고, 오른손 반동으로 닫힙니다.
	const float ReloadLeftAlpha = bReloading && TwoHandAlpha <= 0.0f ? ReloadLeftHandIn(ReloadProgress) : 0.0f;
	if (TwoHandAlpha <= 0.0f && ReloadLeftAlpha <= 0.0f) return;
	PlayerBodyPose::FArmSettings Left;
	Left.bLeft = true;
	Left.EyeOffset = EyeOffset;
	Left.HandOffset = TwoHandLeftOffset;
	Left.ElbowHint = TwoHandLeftElbowHint;
	Left.HandRotation = TwoHandLeftRotation.Quaternion();
	// 아이템이 받칠 자리를 정해 두었으면 왼손은 그 자리를 따라갑니다. 총열이 꺾여도 손이 총열에 붙어 있습니다.
	FVector Support;
	// 받칠 자리는 화면에 그려진 아이템에서 바로 읽으므로 이미 이 몸 기준입니다. 3인칭 보정을 다시 하면 손이 손잡이에서 벗어납니다
	bool bOnItem = false;
	if (bHasHoldPose)
	{
		// 장전하며 오른손이 움직여도 왼손은 총을 따라가도록 오른손 기준으로 붙입니다.
		const FTransform Hand = HoldPoseLeft.Hand * HoldPoseRight.Hand.Inverse() * FTransform(Right.HandRotation, Right.HandOffset);
		Left.HandOffset = Hand.GetLocation();
		Left.HandRotation = Hand.GetRotation();
		Left.ElbowHint = Aim.TransformPosition(HoldPoseLeft.Elbow);
		Left.FingerPose = &HoldPoseLeft.Fingers;
	}
	else if (HeldDefaults && !HeldDefaults->GetSupportHandPoint().IsZero()
		&& GetHeldPointFromEyes(PoseMesh, Look, EyeOffset, HeldDefaults->GetSupportHandPoint(), true, Support))
	{
		Left.HandOffset = Support + TwoHandSupportOffset;
		bOnItem = true;
		// 손잡이를 옆에서 쥐는 아이템은 왼손도 아이템에 맞춰 돌립니다
		FTransform ItemFromEyes;
		if (HeldDefaults->TurnsSupportHand() && GetHeldPartFromEyes(PoseMesh, Look, EyeOffset, ItemFromEyes))
			Left.HandRotation = ItemFromEyes.GetRotation() * HeldDefaults->GetSupportHandRotation().Quaternion();
	}
	// 왼손은 아래에서 새 탄 두 발을 가져와 약실 바로 뒤에 맞춘 뒤 밀어 넣고 다시 내려갑니다. 손 자리는 열린 총열을 기준으로 잡습니다.
	const AShotgunItem* Gun = Cast<AShotgunItem>(Inventory ? Inventory->GetEquippedItem() : nullptr);
	FTransform PartFromEyes;
	const bool bShellHand = bReloading && Gun && GetHeldPartFromEyes(PoseMesh, Look, EyeOffset, PartFromEyes);
	if (bShellHand)
	{
		const float Pull = ReloadShellPull * (1.0f - ReloadPush(ReloadProgress));
		const FTransform OnBarrels = ReloadHandOnBarrels * FTransform(FVector(-Pull, 0.0f, 0.0f)) * PartFromEyes;
		const float Approach = ReloadApproach(ReloadProgress);
		const FVector From = ReloadLeftAlpha > 0.0f ? ReloadPocketOffset : Left.HandOffset;
		Left.HandOffset = FMath::Lerp(From, OnBarrels.GetLocation(), Approach);
		Left.HandRotation = OnBarrels.GetRotation();
		Left.FingerPose = nullptr;
	}
	Left.FingerCurl = bShellHand ? ReloadHandFingerCurl : HeldFingerCurl;
	Left.ThumbCurl = bShellHand ? ReloadHandThumbCurl : HeldThumbCurl;
	Left.MaxStretch = TwoHandLeftMaxStretch;
	// 손잡이를 옆에서 쥐는 아이템은 왼손도 오른손과 같은 손가락 모양으로 감아 쥡니다
	if (bOnItem && HeldDefaults->TurnsSupportHand())
	{
		Left.FingerCurl = HeldDefaults->GetHandFingerCurl();
		Left.ThumbCurl = HeldDefaults->GetHandThumbCurl();
		Left.FingerSpread = HeldDefaults->GetHandFingerSpread();
		Left.EachFingerJointCurl = &HeldDefaults->GetHandFingerJointCurls();
		Left.ThumbRootRotation = HeldDefaults->GetHandThumbRotation().Quaternion();
	}
	if (bThirdPerson && !bShellHand)
	{
		if (!bOnItem) Left.HandOffset = ToThirdPerson(Left.HandOffset);
		Left.ElbowHint = ToThirdPerson(Left.ElbowHint);
	}
	Left.bLockShoulder = !bThirdPerson;
	PlayerBodyPose::ApplyArm(PoseMesh, Look, Left, FMath::Max(TwoHandAlpha, ReloadLeftAlpha));
}

bool ADimhallowCharacter::GetHeldPointFromEyes(USkeletalMeshComponent* PoseMesh, const FQuat& Look, const FVector& EyeOffset,
	const FVector& Point, bool bOnPart, FVector& OutFromEyes) const
{
	// 손에 든 메시의 지난 프레임 위치를 읽습니다. 한 프레임 늦어도 손은 부드럽게 따라갑니다.
	const bool bFirstPerson = PoseMesh == FirstPersonMesh;
	const UStaticMeshComponent* Part = bFirstPerson ? LocalHeldPartMesh : ThirdPersonHeldPartMesh;
	const UStaticMeshComponent* Held = bFirstPerson ? LocalHeldMesh : ThirdPersonHeldMesh;
	const UStaticMeshComponent* Source = bOnPart && Part->IsVisible() ? Part : Held;
	const int32 Head = PoseMesh->GetBoneIndex(TEXT("head"));
	if (!Source->IsVisible() || !PoseMesh->GetComponentSpaceTransforms().IsValidIndex(Head)) return false;
	const FVector InMesh = PoseMesh->GetComponentTransform().InverseTransformPosition(Source->GetComponentTransform().TransformPosition(Point));
	const FVector Eye = PoseMesh->GetComponentSpaceTransforms()[Head].TransformPosition(EyeOffset);
	OutFromEyes = Look.UnrotateVector(InMesh - Eye);
	return true;
}

bool ADimhallowCharacter::GetHeldPartFromEyes(USkeletalMeshComponent* PoseMesh, const FQuat& Look, const FVector& EyeOffset, FTransform& OutFromEyes) const
{
	const bool bFirstPerson = PoseMesh == FirstPersonMesh;
	const UStaticMeshComponent* Part = bFirstPerson ? LocalHeldPartMesh : ThirdPersonHeldPartMesh;
	const UStaticMeshComponent* Held = bFirstPerson ? LocalHeldMesh : ThirdPersonHeldMesh;
	const UStaticMeshComponent* Source = Part->IsVisible() ? Part : Held;
	const int32 Head = PoseMesh->GetBoneIndex(TEXT("head"));
	if (!Source->IsVisible() || !PoseMesh->GetComponentSpaceTransforms().IsValidIndex(Head)) return false;
	const FTransform Eyes(Look, PoseMesh->GetComponentSpaceTransforms()[Head].TransformPosition(EyeOffset));
	OutFromEyes = Source->GetComponentTransform().GetRelativeTransform(PoseMesh->GetComponentTransform()).GetRelativeTransform(Eyes);
	OutFromEyes.SetScale3D(FVector::OneVector);
	return true;
}

void ADimhallowCharacter::ToggleDebugOrbitCamera(float Distance, float Yaw)
{
	if (!IsLocallyControlled()) return;
	bDebugOrbit = !bDebugOrbit;
	if (Distance > 0.0f) DebugOrbitDistance = Distance;
	// 처음에는 캐릭터 정면에서 바라봅니다.
	if (bDebugOrbit) DebugOrbitRotation = FRotator(-10.0f, GetActorRotation().Yaw + Yaw, 0.0f);
	FirstPersonCameraComponent->SetActive(!bDebugOrbit);
	DebugOrbitCamera->SetActive(bDebugOrbit);
	ApplyDebugOrbitVisibility();
	if (bDebugOrbit) UpdateDebugOrbitCamera();
}

void ADimhallowCharacter::UpdateDebugOrbitCamera()
{
	const FVector Pivot = GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	DebugOrbitCamera->SetWorldLocationAndRotation(Pivot - DebugOrbitRotation.Vector() * DebugOrbitDistance, DebugOrbitRotation);
	// 아이템을 바꾸면 손에 든 메시가 새로 만들어지므로 매번 보이게 맞춥니다.
	ApplyDebugOrbitVisibility();
}

void ADimhallowCharacter::ApplyDebugOrbitVisibility()
{
	// 둘러볼 때는 다른 사람이 보는 3인칭 몸과 아이템을 내 화면에도 그리고, 1인칭 팔은 숨깁니다.
	const EFirstPersonPrimitiveType BodyType = bDebugOrbit ? EFirstPersonPrimitiveType::None : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	TArray<UPrimitiveComponent*> Body = { GetMesh(), ThirdPersonHeldMesh, ThirdPersonHeldPartMesh, ThirdPersonHeldPart2Mesh };
	Body.Append(ThirdPersonReloadShells); Body.Append(ThirdPersonEjectShells);
	for (UPrimitiveComponent* Part : Body)
	{
		Part->SetOwnerNoSee(!bDebugOrbit);
		Part->SetFirstPersonPrimitiveType(Part == GetMesh() ? EFirstPersonPrimitiveType::None : BodyType);
		// 발전기를 수리하는 동안 손에 든 아이템은 보이지 않습니다.
		if (Part != GetMesh()) Part->SetHiddenInGame(bRepairHidesItem);
	}
	TArray<UPrimitiveComponent*> Arms = { FirstPersonMesh, LocalHeldMesh, LocalHeldPartMesh, LocalHeldPart2Mesh };
	Arms.Append(LocalReloadShells); Arms.Append(LocalEjectShells);
	// 기어가는 동안에는 1인칭 몸의 상체가 낮아진 카메라 앞을 가리므로 숨깁니다.
	// 동료 어깨에 메여 있는 동안도 1인칭 몸이 카메라 앞에 걸리므로 숨깁니다.
	for (UPrimitiveComponent* Part : Arms) Part->SetHiddenInGame(bDebugOrbit || bPlayingCrawl || ShoulderCarrier || (Part != FirstPersonMesh && bRepairHidesItem));
}

bool ADimhallowCharacter::IsSpectatingCaptor() const
{
	const AMonsterBase* Captor = Cast<AMonsterBase>(Executor);

	return Captor && Captor->SpectatesWhileHeld();
}

void ADimhallowCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	// 끌려가는 동안에는 반드시 관전 카메라로 봅니다. 카메라 컴포넌트를 켜고 끄는 것만으로는
	// 어느 쪽이 쓰일지 컴포넌트 등록 순서에 달려 있어서, 1인칭 카메라가 그대로 쓰이곤 했습니다
	const AMonsterBase* Captor = bSpectating ? Cast<AMonsterBase>(Executor) : nullptr;

	// 틱에서 잡아둔 자리를 쓰면 그 뒤에 괴물이 움직인 만큼 화면에서 밀립니다.
	// 카메라를 계산하는 이 시점에 괴물의 현재 위치로 다시 구하면 지연이 없습니다
	if (Captor && DebugOrbitCamera)
	{
		const FVector Target = Captor->GetSpectatePivot();
		// 멀리 떨어졌으면(막 잡혔거나 순간이동) 바로 붙이고, 평소에는 부드럽게 따라갑니다.
		// 괴물이 급히 방향을 꺾을 때 화면이 덜컥거리는 것을 눌러 줍니다
		SpectatePivotNow = FVector::DistSquared(SpectatePivotNow, Target) > FMath::Square(400.0f)
			? Target
			: FMath::VInterpTo(SpectatePivotNow, Target, DeltaTime, SpectateFollowSpeed);

		const FVector Eye = SpectatePivotNow - DebugOrbitRotation.Vector() * FMath::Max(SpectateCurrentDistance, SpectateMinDistance);
		OutResult.Location = Eye;
		OutResult.Rotation = (SpectatePivotNow - Eye).Rotation();
		OutResult.FOV = DebugOrbitCamera->FieldOfView;
		return;
	}

	Super::CalcCamera(DeltaTime, OutResult);
	// 동료에게 맞아 쓰러지는 동안 1인칭 화면도 쓰러지는 몸의 머리를 따라갑니다. 카메라가 머리뼈에 붙은 자리와 방향 그대로 씁니다
	FTransform Head;
	if (KnockDownAlpha > 0.0f && FirstPersonCameraComponent && GetKnockDownBoneWorld(TEXT("head"), Head))
	{
		const FTransform Eye = FTransform(FRotator(0.0f, 90.0f, -90.0f), FVector(-2.8f, 5.89f, 0.0f)) * Head;
		const float Alpha = FMath::SmoothStep(0.0f, 1.0f, KnockDownAlpha);
		OutResult.Location = FMath::Lerp(OutResult.Location, Eye.GetLocation(), Alpha);
		OutResult.Rotation = FQuat::Slerp(OutResult.Rotation.Quaternion(), Eye.GetRotation(), Alpha).Rotator();
	}
	// 주먹에 맞은 사람 화면은 맞은 방향으로 확 꺾였다가 돌아옵니다
	if (IsLocallyControlled() && PunchedStart >= 0.0)
	{
		const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - PunchedStart) / PunchedViewJerkTime;
		if (T >= 0.0f && T < 1.0f)
		{
			const float Snap = T < 0.12f ? T / 0.12f : FMath::InterpEaseInOut(1.0f, 0.0f, (T - 0.12f) / 0.88f, 2.0f);
			OutResult.Rotation.Yaw += PunchedJerkDirection.X * PunchedViewJerk * Snap;
			OutResult.Rotation.Pitch += PunchedJerkDirection.Y * PunchedViewJerk * Snap;
			OutResult.Rotation.Roll += PunchedJerkDirection.X * PunchedViewJerk * 0.5f * Snap;
		}
	}
	// 주먹이 맞았을 때 내 화면이 맞은 쪽으로 살짝 튕겼다 돌아옵니다
	if (IsLocallyControlled() && PunchHitStopStart >= 0.0 && PunchCameraKickTime > 0.0f)
	{
		const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - PunchHitStopStart) / PunchCameraKickTime;
		if (T >= 0.0f && T < 1.0f)
		{
			const float Kick = FMath::Sin(PI * FMath::Min(T * 3.0f, 1.0f)) * (1.0f - T);
			const float Shake = FMath::Sin(T * PI * 6.0f) * (1.0f - T);
			OutResult.Rotation.Pitch -= PunchCameraKick * Kick;
			OutResult.Rotation.Roll += PunchCameraKick * 0.6f * Shake;
			OutResult.Location += OutResult.Rotation.Vector() * PunchCameraPush * Kick;
		}
	}
}

void ADimhallowCharacter::SetSpectatingCaptor(bool bOn)
{
	// 끌려가는 본인 화면, 또는 그 사람을 관전하는 사람 화면에서만 켭니다. 끄는 것은 언제나 됩니다
	if (bSpectating == bOn || (bOn && !IsLocallyControlled() && !GetFirstPersonViewer()))
	{
		return;
	}

	bSpectating = bOn;
	UE_LOG(LogDimhallow, Log, TEXT("[Spectate] %s spectating=%d executor=%s"), *GetName(), bOn ? 1 : 0, *GetNameSafe(Executor));

	// 어깨에 걸쳐진 동안 몸의 방향은 괴물이 정합니다. 그대로 두면 내 컨트롤러가 매 프레임
	// 내 폰을 자기 시선 쪽으로 돌려놔서, 내 화면에서만 몸이 엉뚱한 방향을 봅니다
	if (IsLocallyControlled())
	{
		if (bOn)
		{
			bYawBeforeCarry = bUseControllerRotationYaw;
			bUseControllerRotationYaw = false;
		}
		else
		{
			bUseControllerRotationYaw = bYawBeforeCarry;
		}
	}

	// 어깨에 걸쳐진 내 몸은 내 화면에도 보여야 합니다. 1인칭 전용으로 그리던 것을 3인칭 몸으로 되돌립니다.
	const EFirstPersonPrimitiveType BodyType = bOn ? EFirstPersonPrimitiveType::None : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	TArray<UPrimitiveComponent*> Body = { GetMesh(), ThirdPersonHeldMesh, ThirdPersonHeldPartMesh, ThirdPersonHeldPart2Mesh };
	Body.Append(ThirdPersonReloadShells); Body.Append(ThirdPersonEjectShells);
	for (UPrimitiveComponent* Part : Body)
	{
		if (!Part) continue;
		Part->SetOwnerNoSee(!bOn && !bDebugOrbit);
		Part->SetFirstPersonPrimitiveType((bDebugOrbit || Part == GetMesh()) ? EFirstPersonPrimitiveType::None : BodyType);
		if (Part != GetMesh()) Part->SetHiddenInGame(bRepairHidesItem);
	}

	// 내 화면만 1인칭에서 관전 카메라로 넘깁니다. 둘러보기(bDebugOrbit)를 켜 둔 상태라면 건드리지 않습니다.
	if (!bDebugOrbit)
	{
		FirstPersonCameraComponent->SetActive(!bOn);
		DebugOrbitCamera->SetActive(bOn);
	}

	TArray<UPrimitiveComponent*> Arms = { FirstPersonMesh, LocalHeldMesh, LocalHeldPartMesh, LocalHeldPart2Mesh };
	Arms.Append(LocalReloadShells); Arms.Append(LocalEjectShells);
	for (UPrimitiveComponent* Part : Arms)
	{
		if (Part) Part->SetHiddenInGame(bOn || bDebugOrbit || bPlayingCrawl || (Part != FirstPersonMesh && bRepairHidesItem));
	}

	if (bOn)
	{
		// 괴물 뒤쪽 위에서 시작해, 끌려가는 방향이 보이게 합니다.
		const FRotator Facing = Executor ? Executor->GetActorRotation() : GetActorRotation();
		DebugOrbitRotation = FRotator(-12.0f, Facing.Yaw + 150.0f, 0.0f);
		SpectateCurrentDistance = SpectateDistance;
		// 첫 프레임은 보간하지 않고 괴물에 바로 맞춥니다
		if (const AMonsterBase* Captor = Cast<AMonsterBase>(Executor)) SpectatePivotNow = Captor->GetSpectatePivot();
		UpdateSpectateCamera(0.0f);
	}
	else if (APlayerController* PC = IsLocallyControlled() ? Cast<APlayerController>(GetController()) : nullptr)
	{
		// 카메라가 돌려놓은 방향을 그대로 이어받아 1인칭으로 돌아갑니다.
		FRotator Back = DebugOrbitRotation;
		Back.Pitch = 0.0f;
		Back.Roll = 0.0f;
		PC->SetControlRotation(Back);
	}
}

bool ADimhallowCharacter::GetSpectateView(FVector& OutEye, FRotator& OutRotation) const
{
	const AMonsterBase* Captor = Cast<AMonsterBase>(Executor);

	if (!Captor)
	{
		return false;
	}

	// the distance was already eased in the tick; only where the monster is now matters here
	const FVector Pivot = Captor->GetSpectatePivot();
	OutEye = Pivot - DebugOrbitRotation.Vector() * FMath::Max(SpectateCurrentDistance, SpectateMinDistance);
	OutRotation = (Pivot - OutEye).Rotation();
	return true;
}

void ADimhallowCharacter::UpdateSpectateCamera(float DeltaSeconds)
{
	const AMonsterBase* Captor = Cast<AMonsterBase>(Executor);

	if (!Captor)
	{
		return;
	}

	const FVector Pivot = Captor->GetSpectatePivot();
	const FVector Back = -DebugOrbitRotation.Vector();

	// 벽이나 바닥을 뚫지 않도록 괴물에서 카메라 자리까지 구를 굴려 봅니다.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpectateCamera), false, this);
	Params.AddIgnoredActor(Captor);
	if (Executor) Params.AddIgnoredActor(Executor);

	float Wanted = SpectateDistance;

	// 괴물 몸 안에서 시작하는 탐색은 첫 프레임부터 막힌 것으로 나옵니다. 그 경우는 무시해야
	// 카메라가 최소 거리까지 당겨져 괴물 몸 안에 박히지 않습니다
	if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Pivot + Back * SpectateDistance, FQuat::Identity,
		ECC_Camera, FCollisionShape::MakeSphere(SpectateProbeRadius), Params) && !Hit.bStartPenetrating)
	{
		Wanted = FMath::Max((Hit.Location - Pivot).Size(), SpectateMinDistance);
	}

	// 막히면 바로 당기고, 길이 열리면 천천히 다시 물러납니다. 그래야 모퉁이에서 화면이 덜컥거리지 않습니다
	SpectateCurrentDistance = Wanted < SpectateCurrentDistance
		? Wanted
		: FMath::FInterpTo(SpectateCurrentDistance, Wanted, DeltaSeconds, SpectateReturnSpeed);

	const FVector Eye = Pivot + Back * SpectateCurrentDistance;
	DebugOrbitCamera->SetWorldLocationAndRotation(Eye, (Pivot - Eye).Rotation());

#if ENABLE_DRAW_DEBUG && !UE_BUILD_SHIPPING
	// Dimhallow.SpectateDebug 1 로 켜면 카메라가 실제로 바라보는 지점이 화면에 표시됩니다.
	// 그려진 괴물과 어긋나 있으면 중심점 계산이 틀린 것이고, 겹쳐 있으면 카메라는 맞는 것입니다
	if (CVarSpectateDebug.GetValueOnGameThread() > 0)
	{
		DrawDebugSphere(GetWorld(), Pivot, 35.0f, 12, FColor::Red, false, -1.0f, 0, 3.0f);
		DrawDebugLine(GetWorld(), Pivot, Eye, FColor::Cyan, false, -1.0f, 0, 2.0f);
		DrawDebugSphere(GetWorld(), GetActorLocation(), 25.0f, 10, FColor::Yellow, false, -1.0f, 0, 2.0f);
	}
#endif
}

void ADimhallowCharacter::PlayHeldRecoil()
{
	LastRecoilTime = GetWorld()->GetTimeSeconds();
}

UStaticMeshComponent* ADimhallowCharacter::GetViewedHeldPart(bool& bOutFirstPerson) const
{
	bOutFirstPerson = IsViewedInFirstPersonHere() && !bDebugOrbit;
	return bOutFirstPerson ? LocalHeldPartMesh : ThirdPersonHeldPartMesh;
}

FTransform ADimhallowCharacter::GetHeldPartViewTransform(const FTransform& PartOffset) const
{
	bool bOwnerView = false;
	const UStaticMeshComponent* Part = GetViewedHeldPart(bOwnerView);
	const FTransform Point = PartOffset * Part->GetComponentTransform();
	if (!bOwnerView) return Point;

	// 1인칭 메시는 카메라 쪽으로 줄이고 다른 시야각으로 그립니다. 화면에서 같은 자리에 보이는 월드 위치로 옮깁니다.
	const UCameraComponent* Camera = FirstPersonCameraComponent;
	FTransform View = Camera->GetComponentTransform();
	// 걸을 때 흔들리는 실제 화면 시점을 기준으로 합니다.
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		if (PC->PlayerCameraManager) View = FTransform(PC->PlayerCameraManager->GetCameraRotation(), PC->PlayerCameraManager->GetCameraLocation());
	const float Scale = Camera->bEnableFirstPersonScale ? Camera->FirstPersonScale : 1.0f;
	const float Spread = Camera->bEnableFirstPersonFieldOfView
		? FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(Camera->FirstPersonFieldOfView * 0.5f)) : 1.0f;
	auto ToScreenWorld = [&](const FVector& Location)
	{
		FVector Local = View.InverseTransformPositionNoScale(Location) * Scale;
		Local.Y *= Spread;
		Local.Z *= Spread;
		return View.TransformPositionNoScale(Local);
	};
	const FVector Location = ToScreenWorld(Point.GetLocation());
	const FVector Ahead = ToScreenWorld(Point.GetLocation() + Point.GetUnitAxis(EAxis::X) * 10.0f);
	return FTransform((Ahead - Location).Rotation(), Location);
}

bool ADimhallowCharacter::IsHoldingTwoHanded() const
{
	const AItemBase* Defaults = ThirdPersonDisplayedItemClass ? ThirdPersonDisplayedItemClass->GetDefaultObject<AItemBase>() : nullptr;
	return Defaults && Defaults->IsHeldWithBothHands();
}

void ADimhallowCharacter::UpdateHeldItemGrip(UStaticMeshComponent* HeldMeshComponent, const FTransform& ItemOffset, TSubclassOf<AItemBase> ItemClass) const
{
	// 손뼈에 붙은 아이템만 맞춥니다. 손 소켓이 없어 카메라에 붙은 경우는 그대로 둡니다.
	if (!HeldMeshComponent || !HeldMeshComponent->IsVisible() || HeldMeshComponent->GetAttachSocketName().IsNone()) return;
	// 손은 HeldHandRotation만큼 돌아가 있으므로, 그만큼 되돌려 아이템이 바라보는 방향을 향하게 합니다.
	const FQuat HandRotation = GetHeldHandRotation(ItemClass);
	const FQuat Grip = FQuat::Slerp(FQuat::Identity, HandRotation.Inverse(), HoldPoseAlpha);
	const FVector GripOffset = FMath::Lerp(HeldItemGripOffset, TwoHandGripOffset, TwoHandAlpha);
	// 손바닥 가운데는 손뼈에 대해 늘 같은 자리라, 손이 어느 쪽으로 돌아가 있든 시선 방향으로 옮겨 씁니다.
	const FQuat PalmTurn = HandRotation * HeldHandRotation.Quaternion().Inverse();
	// 아이템마다 손에 쥐는 지점과 각도가 다르므로, 그 지점이 손바닥에 오도록 아이템을 옮깁니다.
	const AItemBase* Defaults = ItemClass ? ItemClass->GetDefaultObject<AItemBase>() : nullptr;
	// 화면에 고정된 아이템은 손뼈가 아이템의 손잡이에 오도록 붙입니다. 손이 고정 자리로 가므로 아이템도 그 자리에 놓입니다.
	if (Defaults && Defaults->IsFixedInView())
	{
		FTransform Placed;
		Placed.Blend(FTransform(ItemOffset.GetRotation(), ItemOffset.GetLocation()), Defaults->GetHandInItem().Inverse(), HoldPoseAlpha);
		// 위치와 방향만 맞추고, 아이템 메시의 크기(지도 종이 등)는 그대로 둡니다.
		Placed.SetScale3D(HeldMeshComponent->GetRelativeScale3D());
		HeldMeshComponent->SetRelativeTransform(Placed);
		return;
	}
	const FQuat ItemRotation = Grip * ItemOffset.GetRotation() * (Defaults ? Defaults->GetHandGripRotation().Quaternion() : FQuat::Identity);
	FVector GripInItem = Defaults ? Defaults->GetHandGripPoint() : FVector::ZeroVector;
	// 3인칭 몸의 손은 1인칭 팔과 모양이 달라서, 아이템마다 3인칭에서만 조금 옮깁니다
	if (HeldMeshComponent == ThirdPersonHeldMesh && Defaults)
	{
		GripInItem -= Defaults->GetThirdPersonGripShift();
#if !UE_BUILD_SHIPPING
		GripInItem -= DebugThirdPersonGripShift;
#endif
	}
	const FVector GripPoint = ItemRotation.RotateVector(GripInItem);
	HeldMeshComponent->SetRelativeLocationAndRotation(
		Grip.RotateVector(PalmTurn.RotateVector(GripOffset) * HoldPoseAlpha + ItemOffset.GetLocation()) - GripPoint, ItemRotation);
}

FQuat ADimhallowCharacter::GetHeldHandRotation(TSubclassOf<AItemBase> ItemClass) const
{
	if (bHasHoldPose && HoldPoseItemClass == ItemClass)
	{
		// 아이템은 조준선을 따라 향하므로, 손에서 조준 방향만큼 되돌린 값을 손 회전으로 씁니다.
		const AItemBase* Defaults = ItemClass->GetDefaultObject<AItemBase>();
		return Defaults->GetHoldPoseTurn().Quaternion().Inverse() * (HoldPoseRight.Hand * GetHoldPoseAim(Defaults)).GetRotation();
	}
	return GetHeldHandTurn(ItemClass) * HeldHandRotation.Quaternion();
}

FTransform ADimhallowCharacter::GetHoldPoseAim(const AItemBase* Defaults) const
{
	if (!Defaults) return FTransform::Identity;
	return FTransform(Defaults->GetHoldPoseTurn(), TwoHandRightOffset + Defaults->GetHoldPoseOffset());
}

void ADimhallowCharacter::BuildHoldPose(TSubclassOf<AItemBase> ItemClass)
{
	HoldPoseItemClass = ItemClass;
	bHasHoldPose = false;
	HoldPoseRight.Fingers.Reset();
	HoldPoseLeft.Fingers.Reset();
	const AItemBase* Defaults = ItemClass ? ItemClass->GetDefaultObject<AItemBase>() : nullptr;
	const UAnimSequence* Anim = Defaults ? Defaults->GetHoldPoseAnimation() : nullptr;
	const USkeleton* Skeleton = Anim ? Anim->GetSkeleton() : nullptr;
	if (!Skeleton) return;
	const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
	const FAnimExtractContext Context(static_cast<double>(Defaults->GetHoldPoseTime()));
	auto Local = [&](int32 Bone)
	{
		FTransform Out;
		Anim->GetBoneTransform(Out, FSkeletonPoseBoneIndex(Bone), Context, false);
		return Out;
	};
	auto InMesh = [&](FName Name)
	{
		FTransform Out = FTransform::Identity;
		for (int32 Bone = Bones.FindBoneIndex(Name); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone)) Out = Out * Local(Bone);
		return Out;
	};
	const FTransform HandR = InMesh(TEXT("hand_r"));
	const FTransform HandL = InMesh(TEXT("hand_l"));
	if (Bones.FindBoneIndex(TEXT("hand_r")) == INDEX_NONE || Bones.FindBoneIndex(TEXT("hand_l")) == INDEX_NONE) return;

	// 총은 오른손에서 왼손으로 이어지는 선을 따라 놓여 있습니다. 손은 그 조준선 기준으로 읽어서, 화면에서는 조준선을 원하는 곳에 둡니다.
	FVector AimLine = HandL.GetLocation() - HandR.GetLocation();
	AimLine.Z = 0.0f;
	if (!AimLine.Normalize()) return;
	const FTransform View(FRotationMatrix::MakeFromXZ(AimLine, FVector::UpVector).ToQuat(), HandR.GetLocation());
	auto Read = [&](FHoldPoseHand& Out, const FTransform& Hand, const TCHAR* Side)
	{
		Out.Hand = Hand.GetRelativeTransform(View);
		Out.Elbow = View.InverseTransformPosition(InMesh(FName(FString::Printf(TEXT("lowerarm_%s"), Side))).GetLocation());
		static const TCHAR* Fingers[] = { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
		for (const TCHAR* Finger : Fingers)
			for (int32 Joint = 1; Joint <= 3; ++Joint)
			{
				const FName Name(FString::Printf(TEXT("%s_%02d_%s"), Finger, Joint, Side));
				const int32 Bone = Bones.FindBoneIndex(Name);
				if (Bone != INDEX_NONE) Out.Fingers.Add(Name, Local(Bone).GetRotation());
			}
	};
	Read(HoldPoseRight, HandR, TEXT("r"));
	Read(HoldPoseLeft, HandL, TEXT("l"));
	bHasHoldPose = true;
}

FQuat ADimhallowCharacter::GetHeldHandTurn(TSubclassOf<AItemBase> ItemClass) const
{
	// 두 손으로 드는 동안은 두 손 자세를 그대로 씁니다.
	const AItemBase* Defaults = ItemClass ? ItemClass->GetDefaultObject<AItemBase>() : nullptr;
	if (!Defaults) return FQuat::Identity;
	return FQuat::Slerp(FQuat::Identity, Defaults->GetHandTurn().Quaternion(), 1.0f - TwoHandAlpha);
}

bool ADimhallowCharacter::ShouldHoldItemForward() const
{
	// 3인칭 표시용 메시는 모든 컴퓨터에서 복제된 장착 상태로 켜고 끕니다.
	return ThirdPersonHeldMesh && ThirdPersonHeldMesh->IsVisible() && !IsDowned() && !HasEscaped();
}

void ADimhallowCharacter::RefreshHeldMesh(UStaticMeshComponent* HeldMeshComponent, UStaticMeshComponent* PartComponent, FTransform& PartBase,
	UStaticMeshComponent* Part2Component, FTransform& Part2Base, USkeletalMeshComponent* ParentMesh, FName Socket, const FTransform& ItemOffset, TSubclassOf<AItemBase> ItemClass,
	TSubclassOf<AItemBase>& CachedClass, bool bFirstPerson)
{
	if (CachedClass == ItemClass) return;
	CachedClass = ItemClass;
	HeldMeshComponent->SetVisibility(false);
	HeldMeshComponent->SetStaticMesh(nullptr);
	HeldMeshComponent->EmptyOverrideMaterials();
	PartComponent->SetVisibility(false);
	PartComponent->SetStaticMesh(nullptr);
	PartComponent->EmptyOverrideMaterials();
	Part2Component->SetVisibility(false);
	Part2Component->SetStaticMesh(nullptr);
	Part2Component->EmptyOverrideMaterials();
	if (!ItemClass) return;

	const AItemBase* Defaults = ItemClass->GetDefaultObject<AItemBase>();
	const UStaticMeshComponent* SourceMesh = Defaults->GetItemMesh();
	if (!SourceMesh || !SourceMesh->GetStaticMesh()) return;
	HeldMeshComponent->SetStaticMesh(SourceMesh->GetStaticMesh());
	for (int32 Index = 0; Index < SourceMesh->GetNumMaterials(); ++Index)
	{
		HeldMeshComponent->SetMaterial(Index, SourceMesh->GetMaterial(Index));
	}

	const bool bHasHandSocket = ParentMesh->DoesSocketExist(Socket);
	USceneComponent* AttachParent = ParentMesh;
	FTransform Offset = ItemOffset;
	if (!bHasHandSocket && bFirstPerson)
	{
		AttachParent = FirstPersonCameraComponent;
		Offset.AddToTranslation(FVector(40.0f, 20.0f, -20.0f));
	}
	else if (!bHasHandSocket)
	{
		// 잘못된 소켓 설정을 몸 중심의 아이템으로 감추지 않고 로그로 알려줍니다.
		UE_LOG(LogDimhallow, Warning, TEXT("[Equipment] %s missing third-person socket: %s"), *GetName(), *Socket.ToString());
		return;
	}
	HeldMeshComponent->AttachToComponent(AttachParent,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale, bHasHandSocket ? Socket : NAME_None);
	Offset.SetScale3D(Offset.GetScale3D() * SourceMesh->GetRelativeScale3D());
	HeldMeshComponent->SetRelativeTransform(Offset);
	HeldMeshComponent->SetVisibility(true);

	// 따로 움직이는 부품은 바닥 메시에 붙은 자리 그대로 손에 든 메시에 붙입니다.
	auto ShowPart = [](const UStaticMeshComponent* SourcePart, UStaticMeshComponent* Part, FTransform& Base)
	{
		if (!SourcePart || !SourcePart->GetStaticMesh()) return;
		Part->SetStaticMesh(SourcePart->GetStaticMesh());
		for (int32 Index = 0; Index < SourcePart->GetNumMaterials(); ++Index)
		{
			Part->SetMaterial(Index, SourcePart->GetMaterial(Index));
		}
		Base = SourcePart->GetRelativeTransform();
		Part->SetRelativeTransform(Base);
		Part->SetVisibility(true);
	};
	ShowPart(Defaults->GetMovingPart(), PartComponent, PartBase);
	ShowPart(Defaults->GetSecondMovingPart(), Part2Component, Part2Base);
}

void ADimhallowCharacter::UpdateHeldPartTurns() const
{
	// 샷건 총열은 장전 동작이 따로 움직입니다. 오르골 크랭크·드럼처럼 아이템이 스스로 돌리는 부품만 여기서 돌립니다.
	const AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr;
	if (!Item || Cast<AShotgunItem>(Item)) return;
	auto Turn = [Item](UStaticMeshComponent* Part, const FTransform& Base, int32 PartIndex)
	{
		if (Part->IsVisible()) Part->SetRelativeTransform(FTransform(Item->GetMovingPartTurn(PartIndex)) * Base);
	};
	Turn(LocalHeldPartMesh, LocalHeldPartBase, 0);
	Turn(ThirdPersonHeldPartMesh, ThirdPersonHeldPartBase, 0);
	Turn(LocalHeldPart2Mesh, LocalHeldPart2Base, 1);
	Turn(ThirdPersonHeldPart2Mesh, ThirdPersonHeldPart2Base, 1);
}

void ADimhallowCharacter::UpdateReloadVisuals(UStaticMeshComponent* PartComponent, const FTransform& PartBase,
	const TArray<TObjectPtr<UStaticMeshComponent>>& Shells, const TArray<TObjectPtr<UStaticMeshComponent>>& EjectShells,
	USkeletalMeshComponent* ArmMesh) const
{
	const AShotgunItem* Gun = Cast<AShotgunItem>(Inventory ? Inventory->GetEquippedItem() : nullptr);
	const bool bPartShown = PartComponent->IsVisible();
	// 총열은 경첩 핀이 있는 부품의 피벗을 축으로 아래로 꺾입니다.
	if (bPartShown)
	{
		const float Open = Gun && ReloadProgress >= 0.0f ? ReloadBarrelOpen(ReloadProgress) * Gun->GetBreakOpenAngle() : 0.0f;
		PartComponent->SetRelativeTransform(FTransform(FRotator(-Open, 0.0f, 0.0f)) * PartBase);
	}
	const bool bActive = bPartShown && Gun && Gun->GetShellMesh() && ReloadProgress >= 0.0f;
	const TArray<FTransform> NoChambers;
	const TArray<FTransform>& Chambers = Gun ? Gun->GetChamberShells() : NoChambers;

	// 총열이 열리면 약실마다 탄피가 하나씩 뒤로 튀어나와 떨어집니다. 쏜 수와 상관없이 늘 약실 수만큼 나옵니다.
	const int32 EjectCount = Chambers.Num();
	const float EjectTime = bActive ? (ReloadProgress - ReloadEjectStart) * Gun->GetReloadDuration() : -1.0f;
	const bool bEjecting = bActive && ReloadProgress >= ReloadEjectStart && ReloadProgress < ReloadEjectEnd;
	const FQuat View = GetBaseAimRotation().Quaternion();
	for (int32 Index = 0; Index < EjectShells.Num(); ++Index)
	{
		UStaticMeshComponent* Shell = EjectShells[Index];
		const bool bShow = bEjecting && Index < EjectCount && Chambers.IsValidIndex(Index);
		Shell->SetVisibility(bShow);
		if (!bShow) continue;
		if (Shell->GetStaticMesh() != Gun->GetShellMesh()) Shell->SetStaticMesh(Gun->GetShellMesh());
		const FTransform Start = Chambers[Index] * PartComponent->GetComponentTransform();
		// 두 탄이 조금 다르게 날아가도록 옆 속도를 나눕니다.
		FVector Velocity = ShellEjectVelocity;
		Velocity.Y += Index == 0 ? -15.0f : 15.0f;
		const FVector Offset = View.RotateVector(Velocity) * EjectTime + FVector(0.0f, 0.0f, -0.5f * 980.0f * EjectTime * EjectTime);
		const FQuat Spin(View.GetRightVector(), FMath::DegreesToRadians(ShellEjectSpin * EjectTime * (Index == 0 ? 1.0f : 1.3f)));
		Shell->SetWorldTransform(FTransform(Spin * Start.GetRotation(), Start.GetLocation() + Offset, Start.GetScale3D()));
	}

	// 새 탄은 왼손이 약실 간격 그대로 쥐고 와서 똑바로 밀어 넣습니다. 다 들어가면 약실에 남고, 총열이 닫히면 가려집니다.
	const bool bShowShells = bActive && AreReloadShellsShown(ReloadProgress);
	const FTransform Hand = ArmMesh->GetSocketTransform(TEXT("hand_l"));
	const bool bInChambers = bShowShells && ReloadPush(ReloadProgress) >= 1.0f;
	const int32 ShellCount = Gun && Gun->GetReloadingShells() > 0 ? Gun->GetReloadingShells() : Chambers.Num();
	for (int32 Index = 0; Index < Shells.Num(); ++Index)
	{
		UStaticMeshComponent* Shell = Shells[Index];
		const bool bShow = bShowShells && Index < ShellCount && Chambers.IsValidIndex(Index);
		Shell->SetVisibility(bShow);
		if (!bShow) continue;
		if (Shell->GetStaticMesh() != Gun->GetShellMesh()) Shell->SetStaticMesh(Gun->GetShellMesh());
		const FTransform InChamber = Chambers[Index] * PartComponent->GetComponentTransform();
		Shell->SetWorldTransform(bInChambers ? InChamber : Chambers[Index] * ReloadHandOnBarrels.Inverse() * Hand);
	}
}

// 출구의 서버 검증을 통과했을 때만 상태를 확정합니다. 세션은 유지해 동료를 기다립니다.
void ADimhallowCharacter::EscapeOnServer()
{
    if (!HasAuthority() || IsOutOfPlay() || bDisconnectDropPending) return;
    StopRepairOnServer();
    bEscaped = true;
    if (AItemBase* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
    Inventory->SetLocked(true);
    OnRep_Escaped();
    ForceNetUpdate();
    UE_LOG(LogDimhallow, Log, TEXT("[Escape][Server] Escaped: %s"), *GetName());
}
void ADimhallowCharacter::OnRep_Escaped()
{
    if (!bEscaped) return;
    if (IsLocallyControlled() && EscapeSound) UGameplayStatics::PlaySound2D(this, EscapeSound);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
    SetFocusedInteractable(nullptr);
    // 리프트를 타고 까매진 화면은, 남은 동료가 있어 판이 이어지면 잠시 뒤 밝혀서 관전하게 합니다.
    // 판이 바로 끝나면(전원 탈출) 까만 채로 로딩으로 넘어가야 하므로, 그 사이 끝났는지 보고 나서 밝힙니다.
    if (IsLocallyControlled())
    {
        FTimerHandle Reveal;
        GetWorldTimerManager().SetTimer(Reveal, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            const APlayerController* PC = Cast<APlayerController>(GetController());
            if (PC && PC->PlayerCameraManager && ARoundState::IsPlaying(GetWorld()))
                PC->PlayerCameraManager->StartCameraFade(PC->PlayerCameraManager->FadeAmount, 0.f, 1.0f, FLinearColor::Black, false, false);
        }), EscapeRevealDelay, false);
    }
}

void ADimhallowCharacter::HandleHealthDepleted()
{
	// 클라이언트도 체력 복제 시 OnDeath를 받지만 상태는 서버만 바꿉니다.
	if (HasAuthority()) DownOnServer();
}

// 몸은 쓰러진 자리에 남겨 동료가 구급상자로 살릴 수 있게 합니다. 인벤토리는 그대로 보관합니다.
void ADimhallowCharacter::BeginExecutionOnServer(AActor* Monster)
{
	if (!HasAuthority() || !Monster || IsOutOfPlay() || Executor) return;
	StopRepairOnServer();
	if (AItemBase* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
	// 안고 있던 배터리는 놓쳐 발밑에 떨어집니다
	if (Inventory->IsHoldingHeavyItem()) Inventory->DropItem(Inventory->GetEquippedItem());
	Inventory->SetLocked(true);
	// 손에 든 것은 놓은 것처럼 보이므로 손전등도 끕니다.
	for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
	{
		if (AFlashlightItem* Flashlight = Cast<AFlashlightItem>(Inventory->GetSlotItem(Slot))) Flashlight->SwitchOffOnServer();
	}
	// 잡혀 있는 동안은 움직이지 못합니다. 괴물이 자기 앞으로 끌어다 둡니다.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	Executor = Monster;
	OnRep_Executor();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Execution][Server] %s grabbed by %s"), *GetName(), *GetNameSafe(Monster));
	// 보고 있던 동료들은 공포 수치가 깎입니다
	UFearComponent::NotifyExecution(this);
}

bool ADimhallowCharacter::IsGrabProtected() const
{
	return Executor || (ExecutionReleaseTime >= 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() - ExecutionReleaseTime < ExecutionReleaseGrace);
}

void ADimhallowCharacter::EndExecutionOnServer()
{
	if (!HasAuthority() || !Executor) return;
	Executor = nullptr;
	// 잡혀 있는 사이 가면 괴물 등 다른 이유로 쓰러지거나 죽었으면, 그때 걸린 잠금과 멈춤을 풀지 않습니다.
	if (!bDead) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (!bDowned && !bEscaped && !ClingingMask) Inventory->SetLocked(false);
	OnRep_Executor();
	ForceNetUpdate();
}

void ADimhallowCharacter::RefreshExecutionView()
{
	const AMonsterBase* Monster = Cast<AMonsterBase>(Executor);
	if (!GetFirstPersonViewer() || !Monster || !Monster->LocksVictimView() || bExecutionBlackout) return;
	// 뿔에 찔린 순간부터 시선은 괴물 머리 한가운데를 똑바로 봐서 화면 가운데에 머리가 멈춰 있게 합니다.
	// 화면 기울기는 괴물 목이 내 기준 좌우로 실제로 기운 각도만 씁니다. 고개를 드는 앞뒤 회전까지 쓰면 화면이 뒤집힙니다
	const FVector Forward = Monster->GetVictimViewCentre() - FirstPersonCameraComponent->GetComponentLocation();
	if (Forward.IsNearlyZero()) return;
	FRotator Now = Forward.Rotation();
	Now.Roll = Monster->GetExecuteViewRoll();

	// 뿔 위에 완전히 걸친 뒤부터는 몸이 괴물 머리에 통째로 붙어 같이 움직이므로(괴물 쪽에서 놓음), 시야도 그 순간
	// 머리 기준 방향을 기억해 두고 머리와 똑같이 돌립니다. 머리를 휘둘러도 내 화면에서는 정수리가 처음 모양 그대로 보입니다
	if (Monster->IsVictimViewSettled())
	{
		const FQuat Head = Monster->GetVictimViewAnchor();
		if (!bViewHeadAxisTaken)
		{
			ViewInHead = Head.Inverse() * GetDrivenView().Quaternion();
			bViewHeadAxisTaken = true;
		}
		Now = (Head * ViewInHead).Rotator();
	}
	SetDrivenView(Now);
}

void ADimhallowCharacter::SetExecutionView(const FRotator& View)
{
	if (GetFirstPersonViewer() && Executor && !bExecutionBlackout) SetDrivenView(View);
}

FRotator ADimhallowCharacter::GetDrivenView() const
{
	if (IsLocallyControlled() && GetController()) return GetController()->GetControlRotation();
	return bSpectatedViewKnown ? SpectatedViewRotation : FirstPersonCameraComponent->GetComponentRotation();
}

void ADimhallowCharacter::SetDrivenView(const FRotator& View)
{
	if (IsLocallyControlled())
	{
		if (AController* Own = GetController()) Own->SetControlRotation(View);
		return;
	}
	// 관전하는 사람 화면: 이번 틱은 전해 받은 시선 대신 여기서 계산한 시선으로 그립니다
	SpectatedViewRotation = View;
	bSpectatedViewKnown = true;
	bExecutionViewDrivenHere = true;
	FirstPersonCameraComponent->SetWorldRotation(View);
}

void ADimhallowCharacter::OnRep_Executor()
{
	RefreshLocalHeldItem();
	// 잡히는 순간 다른 사람 화면의 몸은 멈춘 것으로 바꿉니다. 사슴처럼 처형 동안 이동 복제를 끄는 괴물은 서버가 멈춘 속도를 보내기 전에 복제가 끊겨,
	// 마지막으로 받은 달리기 속도가 그대로 남아 몸이 처형 내내 달리기 모션을 합니다
	if (Executor && !HasAuthority() && !IsLocallyControlled())
	{
		GetCharacterMovement()->StopMovementImmediately();
		FRepMovement& Movement = GetReplicatedMovement_Mutable();
		Movement.LinearVelocity = FVector::ZeroVector;
		Movement.Acceleration = FVector::ZeroVector;
	}
	// 뿔에 걸려 들려 있는 동안은 괴물 몸과 부딪히지 않게 합니다. 부딪히면 괴물이 밀려나거나 떨립니다.
	const AMonsterBase* Hanger = Cast<AMonsterBase>(Executor);
	const bool bHung = Hanger && Hanger->HangsVictim();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bHung ? ECR_Ignore : ECR_Block);
	// 걸려 있는 동안 내 화면의 1인칭 팔은 숨깁니다. 대기 자세 그대로 화면 아래에 떠 있으면 찔린 느낌이 깨집니다.
	// 놓여날 때는 평소 규칙(ApplyDebugOrbitVisibility)으로 되돌립니다. 처형 뒤에는 기절해 기어가므로 1인칭 몸을 계속 숨겨야
	// 낮아진 카메라 앞에 내 얼굴과 상체가 보이지 않습니다.
	ApplyDebugOrbitVisibility();
	// 1인칭 팔은 이 캐릭터의 시점으로 보는 화면(본인·관전자)에만 그려지므로 모든 컴퓨터에서 똑같이 숨겨도 됩니다
	if (bHung) FirstPersonMesh->SetHiddenInGame(true);
	// 어깨에 메여 끌려가는 동안에는 내 화면을 관전 카메라로 바꿉니다. 위에서 되돌린 보이기 규칙 뒤에 와야
	// 관전 중 몸과 팔을 어떻게 보일지가 덮이지 않습니다. 이 사람을 관전하는 사람 화면도 같은 카메라로 바꿉니다
	SetSpectatingCaptor(IsSpectatingCaptor() && (IsLocallyControlled() || GetFirstPersonViewer()));
	if (!Executor)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (PC->IsLocalController())
			{
				FRotator Level = PC->GetControlRotation();
				Level.Roll = 0.0f;
				PC->SetControlRotation(Level);
				if (bHurtFlashing && PC->PlayerCameraManager && !bExecutionBlackout) PC->PlayerCameraManager->StopCameraFade();
			}
		}
		bHurtFlashing = false;
		bViewLockedToMonster = false;
		bViewHeadAxisTaken = false;
	}
	bExecutionLookSnapped = false;
	// 놓여나면 까만 화면이 걷히면서 기절한 시점으로 돌아옵니다.
	if (!Executor && bExecutionBlackout)
	{
		bExecutionBlackout = false;
		// 본인 화면, 또는 이 사람을 관전하는 사람 화면
		if (APlayerController* PC = GetFirstPersonViewer())
			if (PC->PlayerCameraManager)
			{
				PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, ExecutionRecoverFadeTime, FLinearColor::Black, false, false);
				// out of the dark into a grey, dim, blurred view that clears slowly, like coming round
				ExecutionWakeStartTime = GetWorld()->GetTimeSeconds();
			}
	}
	// 잡힌 사람 시점으로 보는 화면(본인·관전자)에서만 괴물 얼굴을 비춥니다. 다른 플레이어 화면에는 이 빛이 없습니다.
	if (AMonsterBase* Monster = Cast<AMonsterBase>(Executor))
	{
		Monster->SetExecuteFaceLight(GetFirstPersonViewer() != nullptr);
		LastExecutor = Monster;
	}
	else if (AMonsterBase* Previous = Cast<AMonsterBase>(LastExecutor.Get()))
	{
		Previous->SetExecuteFaceLight(false);
		LastExecutor = nullptr;
	}
	// 잡힌 플레이어 자신의 화면에서만 조작을 막습니다. 시선은 Tick에서 괴물 머리로 돌립니다.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		// 막은 횟수가 쌓이는 방식이라, 놓였다가 바로 다른 괴물에게 잡힌 것이 한 번에 전해져도 한 번만 막습니다
		if (PC->IsLocalController() && bExecutionBlocksInput != (Executor != nullptr))
		{
			bExecutionBlocksInput = Executor != nullptr;
			PC->SetIgnoreMoveInput(bExecutionBlocksInput);
			PC->SetIgnoreLookInput(bExecutionBlocksInput);
		}
	}
}

void ADimhallowCharacter::DownOnServer()
{
	if (!HasAuthority() || IsOutOfPlay() || bDisconnectDropPending) return;
	StopRepairOnServer();
	// 오르골·무전기처럼 누르고 있던 사용을 끝냅니다. 장착 상태는 유지합니다.
	if (AItemBase* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
	// 안고 있던 배터리는 놓쳐 발밑에 떨어집니다
	if (Inventory->IsHoldingHeavyItem()) Inventory->DropItem(Inventory->GetEquippedItem());
	// 쓰러지면 가진 손전등을 모두 끕니다. 기어가는 동안에는 손에 든 것이 보이지 않고, 인벤토리도 잠겨 다시 켤 수 없습니다.
	for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
	{
		if (AFlashlightItem* Flashlight = Cast<AFlashlightItem>(Inventory->GetSlotItem(Slot))) Flashlight->SwitchOffOnServer();
	}
	// 기절하면 줍기는 막고, 칸 고르기와 버리기는 계속 됩니다.
	Inventory->SetLocked(true, true);
	bDowned = true;
	// BleedOutTime 안에 구조되지 않으면 완전히 죽습니다.
	DownedServerTime = GetWorld()->GetGameState() ? GetWorld()->GetGameState()->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	if (BleedOutTime > 0.f) GetWorldTimerManager().SetTimer(BleedOutTimer, this, &ADimhallowCharacter::DieOnServer, BleedOutTime, false);
	OnRep_Downed();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Downed][Server] Downed: %s"), *GetName());
}

float ADimhallowCharacter::GetGiveUpProgress() const
{
	if (GiveUpHoldStart < 0.0 || !GetWorld()) return -1.0f;
	return FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - GiveUpHoldStart) / FMath::Max(GiveUpHoldTime, 0.01f), 0.0f, 1.0f);
}

void ADimhallowCharacter::ServerGiveUp_Implementation()
{
	if (!bDowned || bDead || bEscaped || Executor) return;
	UE_LOG(LogDimhallow, Log, TEXT("[Downed][Server] %s gave up"), *GetName());
	GetWorldTimerManager().ClearTimer(BleedOutTimer);
	DieOnServer();
}

void ADimhallowCharacter::DieOnServer()
{
	if (!HasAuthority() || !bDowned || bDead || bEscaped) return;
	bDead = true;
	// 가진 것은 모두 쓰러진 자리 둘레에 떨어뜨려 동료가 주울 수 있게 합니다.
	Inventory->SetLocked(true);
	LeaveRelicOnServer();
	Inventory->DropAllItemsAround();
	OnRep_Dead();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Downed][Server] Died after %.0f s down: %s"), BleedOutTime, *GetName());
}

void ADimhallowCharacter::LeaveRelicOnServer()
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARelicItem* Relic = GetWorld()->SpawnActor<ARelicItem>(ARelicItem::StaticClass(), GetActorTransform(), Params);
	if (!Relic) return;
	Relic->SetDeceased(this);
	// 시체에 묻히지 않게 바로 옆 바닥부터 찾고, 둘레가 다 막혔으면 몸이 있는 바닥에 그냥 둡니다
	for (const float Radius : { 75.0f, 110.0f, 40.0f, 0.0f })
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const float Angle = FMath::DegreesToRadians(GetActorRotation().Yaw + 60.0f + Step * 45.0f);
			if (Inventory->GiveItemOnFloor(Relic, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius)) return;
		}
	Relic->OnDropped(GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight()), FRotator(0, GetActorRotation().Yaw, 0));
}

bool ADimhallowCharacter::ReturnFromDeathOnServer(const FVector& Floor, float Yaw)
{
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0) return false;
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld()) || !bDead || bEscaped || bDisconnectDropPending || IsActorBeingDestroyed()) return false;
	UHealthComponent* Health = FindComponentByClass<UHealthComponent>();
	if (!Health || !Health->Revive(ReviveHealthFraction)) return false;
	GetWorldTimerManager().ClearTimer(BleedOutTimer);
	DownedServerTime = -1.0;
	bDowned = false;
	bDead = false;
	Inventory->SetLocked(false);
	// 몸을 먼저 되돌려야 빈자리 검사가 맞습니다
	OnRep_Dead();
	const FRotator Facing(0.0f, Yaw, 0.0f);
	const FVector Stand = Floor + FVector(0, 0, GetSimpleCollisionHalfHeight() + 3.0f);
	if (!TeleportTo(Stand, Facing)) TeleportTo(Stand, Facing, false, true);
	if (AController* PC = GetController()) PC->SetControlRotation(Facing);
	if (!IsLocallyControlled()) ClientReturnFromDeath(GetActorLocation(), Yaw);
	OnRep_Downed();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Downed][Server] Returned from death: %s"), *GetName());
	return true;
}

void ADimhallowCharacter::ClientReturnFromDeath_Implementation(FVector Location, float Yaw)
{
	SetActorLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* PC = GetController()) PC->SetControlRotation(FRotator(0.0f, Yaw, 0.0f));
}

void ADimhallowCharacter::OnRep_Dead()
{
	if (!bDead)
	{
		// 제단에서 되살아났습니다. 늘어진 몸을 다시 캡슐에 붙이고 처음 상태로 되돌립니다.
		const ADimhallowCharacter* Default = GetClass()->GetDefaultObject<ADimhallowCharacter>();
		if (USkeletalMeshComponent* Body = GetMesh(); Body && bRagdolled)
		{
			Body->SetSimulatePhysics(false);
			Body->SetAllBodiesSimulatePhysics(false);
			Body->SetCollisionProfileName(Default->GetMesh()->GetCollisionProfileName());
			Body->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			Body->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset());
			Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		}
		bRagdolled = false;
		bPlayingCrawl = false;
		if (GetMesh()) GetMesh()->SetPlayRate(1.f);
		GetCapsuleComponent()->SetCollisionEnabled(Default->GetCapsuleComponent()->GetCollisionEnabled());
		bUseControllerRotationYaw = Default->bUseControllerRotationYaw;
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		ApplyDebugOrbitVisibility();
		if (IsLocallyControlled())
		{
			SpectateTarget.Reset();
			RefreshSpectateView();
		}
		return;
	}
	// 몸은 그 자리에 멈추고, 내 화면은 다른 플레이어 관전으로 넘어갑니다.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	// 관전하며 마우스를 돌려도 시체가 따라 돌지 않게 합니다.
	bUseControllerRotationYaw = false;
	// 뼈가 빠진 듯 축 늘어지게 물리(래그돌)로 넘깁니다. 모양만의 일이라 각 컴퓨터가 따로 계산합니다.
	if (USkeletalMeshComponent* Body = GetMesh(); Body && Body->GetPhysicsAsset())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCollisionProfileName(TEXT("Ragdoll"));
		Body->SetAllBodiesSimulatePhysics(true);
		Body->SetSimulatePhysics(true);
		Body->WakeAllRigidBodies();
		bPlayingCrawl = false;
		bRagdolled = true;
	}
	else if (USkeletalMeshComponent* Still = GetMesh()) Still->SetPlayRate(0.f);
	if (IsLocallyControlled())
	{
		SpectateTarget.Reset();
		RefreshSpectateView();
	}
}

float ADimhallowCharacter::GetBleedOutRemaining() const
{
	if (!bDowned || bDead || bEscaped || DownedServerTime < 0.0 || BleedOutTime <= 0.f) return -1.f;
	const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Max(0.f, BleedOutTime - static_cast<float>(Now - DownedServerTime));
}

bool ADimhallowCharacter::ReviveOnServer()
{
	// 탈출 리프트가 출발하면 아무도 되살아나지 못합니다
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0) return false;
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld()) || !bDowned || bDead || bDisconnectDropPending || IsActorBeingDestroyed()) return false;
	UHealthComponent* Health = FindComponentByClass<UHealthComponent>();
	if (!Health || !Health->Revive(ReviveHealthFraction)) return false;
	GetWorldTimerManager().ClearTimer(BleedOutTimer);
	DownedServerTime = -1.0;
	bDowned = false;
	Inventory->SetLocked(false);
	OnRep_Downed();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Downed][Server] Revived: %s"), *GetName());
	return true;
}

void ADimhallowCharacter::OnRep_Downed()
{
	if (bDowned)
	{
		GetCharacterMovement()->StopMovementImmediately();
		StopJumping();
		// Keep falling if downed in mid-air; retain normal collision and walking otherwise.
		if (CanMoveInCurrentState() && GetCharacterMovement()->MovementMode == MOVE_None)
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		SetFocusedInteractable(nullptr);
	}
	else if (CanPlay())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	if (IsLocallyControlled())
	{
		SpectateTarget.Reset();
		RefreshSpectateView();
	}
	UpdateDownedAnimation();
	// getting back up after being revived
	if (bSoundWasDowned && !bDowned && !bDead && ReviveSound && GetNetMode() != NM_DedicatedServer)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(CrawlSoundRadius);
		UGameplayStatics::PlaySoundAtLocation(this, ReviveSound, GetActorLocation(), FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
	}
	if (bDowned && !bSoundWasDowned) NextHeartbeatTime = GetWorld()->GetTimeSeconds() + 0.3f;
	bSoundWasDowned = bDowned;
	OnDownedChanged(bDowned);
}

void ADimhallowCharacter::UpdateRepairViewLimit()
{
	if (!IsLocallyControlled()) return;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Camera) return;
	const bool bWant = RepairPoseGenerator != nullptr && bRepairViewYawKnown && RepairViewHalfAngle < 180.f;
	if (bWant && !bRepairViewLimited)
	{
		// centred on the way the repair spot faces, once the repair has put us there
		const float Yaw = RepairViewYaw;
		Camera->ViewYawMin = Yaw - RepairViewHalfAngle;
		Camera->ViewYawMax = Yaw + RepairViewHalfAngle;
		bRepairViewLimited = true;
	}
	else if (!bWant && bRepairViewLimited)
	{
		const APlayerCameraManager* Defaults = GetDefault<APlayerCameraManager>(Camera->GetClass());
		Camera->ViewYawMin = Defaults->ViewYawMin;
		Camera->ViewYawMax = Defaults->ViewYawMax;
		bRepairViewLimited = false;
		bRepairViewYawKnown = false;
	}
}

void ADimhallowCharacter::UpdateDownedSounds()
{
	if (!bDowned || bDead || bEscaped || GetNetMode() == NM_DedicatedServer) return;
	const float Now = GetWorld()->GetTimeSeconds();
	// only the downed player (and whoever spectates them) hears their heart, beating closer together (same pitch) as the time to be revived runs out
	if (GetFirstPersonViewer() && HeartbeatSound && Now >= NextHeartbeatTime)
	{
		const float Remaining = GetBleedOutRemaining();
		const float Left = Remaining >= 0.f && BleedOutTime > 0.f ? FMath::Clamp(Remaining / BleedOutTime, 0.f, 1.f) : 1.f;
		NextHeartbeatTime = Now + FMath::Lerp(HeartbeatFastInterval, HeartbeatSlowInterval, Left);
		UGameplayStatics::PlaySound2D(this, HeartbeatSound, HeartbeatVolume);
		LastHeartbeatTime = Now;
	}
	// drags take turns while crawling, closer together when crawling faster
	const float Speed = GetVelocity().Size2D();
	const float Rate = DownedCrawlAnimationSpeed > 0.f ? FMath::Clamp(Speed / DownedCrawlAnimationSpeed, 0.f, DownedCrawlMaxPlayRate) : 0.f;
	if (CrawlSounds.Num() > 0 && Rate > 0.2f && Now >= NextCrawlSoundTime)
	{
		USoundBase* Sound = CrawlSounds[NextCrawlSound % CrawlSounds.Num()];
		++NextCrawlSound;
		NextCrawlSoundTime = Now + CrawlSoundInterval / Rate;
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(CrawlSoundRadius);
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), FRotator::ZeroRotator, 1.f, FMath::FRandRange(0.94f, 1.06f), 0.f, Attenuation);
	}
	else if (Rate <= 0.2f)
	{
		NextCrawlSoundTime = FMath::Min(NextCrawlSoundTime, Now + 0.15f);
	}
}

float ADimhallowCharacter::GetCarryMoveSpeed() const
{
	// 배터리·무거운 폐기물을 안고 있을 때 속도 상한(0이면 제한 없이 평소처럼 걷고 뜁니다). 장착 상태는 모든 컴퓨터에 복제되어 이동 예측도 같습니다.
	const AItemBase* Held = Inventory ? Inventory->GetEquippedItem() : nullptr;
	if (!Held || bDowned || Held->GetCarryMoveSpeed() <= 0.0f) return -1.0f;
	// 달리면 걷는 속도의 CarrySprintScale배가 됩니다. 달리는 상태도 모든 컴퓨터에 복제됩니다
	return Held->GetCarryMoveSpeed() * (IsSprintingNow() ? CarrySprintScale : 1.0f);
}

float ADimhallowCharacter::GetTeammateCarryMoveSpeed() const
{
	// 동료를 메고 있으면 걷기만 됩니다. 메고 있는 동료는 모든 컴퓨터에 복제되어 이동 예측도 같습니다
	return CarriedTeammate && !bDowned ? CarryTeammateMoveSpeed : -1.0f;
}

bool ADimhallowCharacter::IsShoulderCarrying() const
{
	if (CarriedTeammate) return true;
	const AItemBase* Held = ThirdPersonDisplayedItemClass ? ThirdPersonDisplayedItemClass->GetDefaultObject<AItemBase>() : nullptr;
	return Held && Held->IsShoulderCarry();
}

bool ADimhallowCharacter::CanCarryTeammate(const ADimhallowCharacter* Teammate) const
{
	// 기어가고 있는(아직 죽지 않은) 동료만, 괴물이나 다른 동료가 잡고 있지 않을 때, 두 손이 빌 수 있을 때 멥니다
	if (!IsValid(Teammate) || Teammate == this || Teammate->IsActorBeingDestroyed() || !Teammate->bDowned || Teammate->bDead || Teammate->bEscaped
		|| Teammate->Executor || Teammate->ShoulderCarrier || Teammate->CarriedTeammate) return false;
	if (!CanPlay() || bDowned || Executor || ShoulderCarrier || CarriedTeammate || ClingingMask || IsKnockedDown()) return false;
	return FVector::Dist(GetActorLocation(), Teammate->GetActorLocation()) <= InteractionDistance + CarryTeammateReachSlack;
}

float ADimhallowCharacter::GetCarryHoldProgress() const
{
	if (CarryHoldStart < 0.0 || !GetWorld()) return -1.0f;
	return FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - CarryHoldStart) / FMath::Max(CarryTeammateHoldTime, 0.01f), 0.0f, 1.0f);
}

ADimhallowCharacter* ADimhallowCharacter::FindCarryableTeammate() const
{
	if (IsOutOfPlay() || CarriedTeammate) return nullptr;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || PC->IsLookInputIgnored()) return nullptr;
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	// 바닥에 엎드린 몸 한가운데를 보고 고릅니다. 캡슐 가운데는 엎드린 몸보다 높이 떠 있습니다
	ADimhallowCharacter* Best = nullptr;
	// 쓰러진 동료 곁의 아이템을 주우려다 동료를 메지 않도록, 몸을 꽤 똑바로 볼 때만 고릅니다
	float BestDot = 0.9f;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Other = *It;
		if (!CanCarryTeammate(Other)) continue;
		const FVector Body = Other->GetMesh() ? Other->GetMesh()->Bounds.Origin : Other->GetActorLocation();
		const FVector ToBody = Body - ViewLocation;
		if (ToBody.Size() > InteractionDistance + 60.0f) continue;
		const float Dot = FVector::DotProduct(ToBody.GetSafeNormal(), ViewRotation.Vector());
		if (Dot > BestDot) { BestDot = Dot; Best = Other; }
	}
	return Best;
}

void ADimhallowCharacter::ServerSetCarriedTeammate_Implementation(ADimhallowCharacter* Teammate)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || PC->GetPawn() != this) return;
	SetCarriedTeammateOnServer(Teammate);
}

bool ADimhallowCharacter::SetCarriedTeammateOnServer(ADimhallowCharacter* Teammate)
{
	if (!HasAuthority()) return false;
	if (Teammate)
	{
		if (!CanCarryTeammate(Teammate)) return false;
		// 두 손으로 동료를 붙잡으므로 하던 일을 멈추고, 안고 있던 짐은 발밑에 내려놓고, 손에 든 것은 넣어 둡니다
		StopRepairOnServer();
		if (AItemBase* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
		if (Inventory->IsHoldingHeavyItem()) Inventory->DropItem(Inventory->GetEquippedItem());
		Inventory->HolsterOnServer();
		Inventory->SetLocked(true);
		CarriedTeammate = Teammate;
		Teammate->ShoulderCarrier = this;
		// 메인 몸은 스스로 기지 못하고, 메는 사람이 매 틱 어깨 위로 옮깁니다
		Teammate->GetCharacterMovement()->StopMovementImmediately();
		Teammate->GetCharacterMovement()->DisableMovement();
		Teammate->OnRep_ShoulderCarrier();
		Teammate->ForceNetUpdate();
		ForceNetUpdate();
		UpdateCarriedTeammate();
		UE_LOG(LogDimhallow, Log, TEXT("[Carry][Server] %s lifted %s"), *GetName(), *Teammate->GetName());
		return true;
	}
	if (!CarriedTeammate) return false;
	ADimhallowCharacter* Down = CarriedTeammate;
	CarriedTeammate = nullptr;
	if (!bDowned && !bDead && !bEscaped && !Executor && !ClingingMask) Inventory->SetLocked(false);
	ForceNetUpdate();
	if (!IsValid(Down)) return true;
	Down->ShoulderCarrier = nullptr;
	// 앞쪽 바닥에 내려놓습니다. 벽에 붙어 있으면 벽 앞까지만, 아래에 바닥이 없으면 내 발밑에 둡니다
	const float HalfHeight = Down->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	FVector Ahead = GetActorLocation() + Forward * (GetCapsuleComponent()->GetScaledCapsuleRadius() + Down->GetCapsuleComponent()->GetScaledCapsuleRadius() + CarryTeammateDropDistance);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CarryDrop), false, this);
	Params.AddIgnoredActor(Down);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Ahead, ECC_Visibility, Params))
		Ahead = Hit.Location - Forward * Down->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FVector Spot = GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(Hit, Ahead + FVector(0.0f, 0.0f, 50.0f), Ahead - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
		Spot = Hit.Location + FVector(0.0f, 0.0f, HalfHeight + 2.0f);
	Down->SetActorLocationAndRotation(Spot, FRotator(0.0f, GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	// 죽어서 늘어진 몸은 그대로 두고, 아직 기절해 있거나 그사이 일으켜졌으면 다시 움직이게 합니다
	if (!Down->bDead) Down->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Down->OnRep_ShoulderCarrier();
	Down->ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Carry][Server] %s set down %s"), *GetName(), *Down->GetName());
	return true;
}

void ADimhallowCharacter::UpdateCarriedTeammate()
{
	if (!CarriedTeammate) return;
	ADimhallowCharacter* Carried = CarriedTeammate;
	// 메인 동료가 일어나거나 죽거나, 내가 쓰러지거나 괴물에게 잡히면 그 자리에 내려놓습니다
	if (HasAuthority() && (!IsValid(Carried) || !Carried->bDowned || Carried->bDead || Carried->bEscaped || Carried->Executor || Carried->ShoulderCarrier != this
		|| !CanPlay() || bDowned || Executor || IsKnockedDown() || ClingingMask))
	{
		SetCarriedTeammateOnServer(nullptr);
		return;
	}
	if (!IsValid(Carried)) return;
	// 모든 컴퓨터에서 같은 계산으로 어깨 위에 올립니다. 몸의 어깨·목뼈에서 자리를 잡아 메는 모션의 들썩임을 그대로 따라갑니다
	const FVector Seat = GetShoulderSeat(GetMesh()) + FVector(0.0f, 0.0f, CarriedTeammateLift);
	Carried->SetActorLocationAndRotation(Seat, FRotator(0.0f, GetActorRotation().Yaw + CarriedTeammateYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ADimhallowCharacter::OnRep_ShoulderCarrier()
{
	// 메인 몸은 메는 사람과 부딪히지 않습니다. 부딪히면 서로 밀어내 떨립니다
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ShoulderCarrier ? ECR_Ignore : ECR_Block);
	if (ShoulderCarrier && !HasAuthority())
	{
		GetCharacterMovement()->StopMovementImmediately();
		FRepMovement& Movement = GetReplicatedMovement_Mutable();
		Movement.LinearVelocity = FVector::ZeroVector;
		Movement.Acceleration = FVector::ZeroVector;
	}
	// 메여 있는 동안 몸의 방향은 메는 사람이 정합니다. 내 컨트롤러가 몸을 시선 쪽으로 돌려놓지 않게 합니다
	if (IsLocallyControlled())
	{
		if (ShoulderCarrier && bUseControllerRotationYaw)
		{
			bYawBeforeShoulder = true;
			bUseControllerRotationYaw = false;
		}
		else if (!ShoulderCarrier && bYawBeforeShoulder && !bDead)
		{
			bUseControllerRotationYaw = true;
		}
		if (!ShoulderCarrier) bYawBeforeShoulder = false;
	}
	UpdateDownedAnimation();
	ApplyDebugOrbitVisibility();
}

FVector ADimhallowCharacter::GetShoulderSeat(const USkeletalMeshComponent* Body) const
{
	if (Body && Body->GetSkeletalMeshAsset())
	{
		const FVector Shoulder = Body->GetBoneLocation(ShoulderSeatBone);
		const FVector Neck = Body->GetBoneLocation(ShoulderSeatNeckBone);
		if (!Shoulder.IsNearlyZero() && !Neck.IsNearlyZero()) return FMath::Lerp(Shoulder, Neck, ShoulderSeatTowardNeck);
	}
	return GetActorLocation() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.5f);
}

void ADimhallowCharacter::UpdateShoulderCarry(float DeltaSeconds)
{
	ShoulderCarryAlpha = FMath::FInterpConstantTo(ShoulderCarryAlpha, IsShoulderCarrying() && !IsOutOfPlay() && !IsKnockedDown() ? 1.0f : 0.0f,
		DeltaSeconds, ShoulderCarryBlendSpeed);
	if (GetNetMode() == NM_DedicatedServer || !ShoulderCarryAnimation || !GetMesh() || !GetMesh()->GetSkeletalMeshAsset()) return;
	if (ShoulderCarryAlpha <= 0.0f)
	{
		if (ShoulderCarryPoseMesh && ShoulderCarryPoseMesh->IsPlaying()) ShoulderCarryPoseMesh->Stop();
		return;
	}
	// 숨긴 복제 몸이 메는 모션을 반복 재생하고, 몸과 1인칭 팔은 그 자세를 읽어 덮습니다(쇠지렛대 휘두르기와 같은 방식)
	if (!ShoulderCarryPoseMesh)
	{
		ShoulderCarryPoseMesh = NewObject<USkeletalMeshComponent>(this, TEXT("ShoulderCarryPoseMesh"));
		// 몸의 자식이면 몸보다 늦게 계산돼 서로 기다리게 되므로 캡슐에 붙입니다. 자세만 읽고 위치는 쓰지 않습니다
		ShoulderCarryPoseMesh->SetupAttachment(GetCapsuleComponent());
		ShoulderCarryPoseMesh->SetSkeletalMeshAsset(GetMesh()->GetSkeletalMeshAsset());
		ShoulderCarryPoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShoulderCarryPoseMesh->SetHiddenInGame(true);
		ShoulderCarryPoseMesh->SetCastShadow(false);
		ShoulderCarryPoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		ShoulderCarryPoseMesh->RegisterComponent();
		GetMesh()->AddTickPrerequisiteComponent(ShoulderCarryPoseMesh);
		if (FirstPersonMesh) FirstPersonMesh->AddTickPrerequisiteComponent(ShoulderCarryPoseMesh);
	}
	const UAnimSingleNodeInstance* Single = ShoulderCarryPoseMesh->GetSingleNodeInstance();
	if (!ShoulderCarryPoseMesh->IsPlaying() || !Single || Single->GetAnimationAsset() != ShoulderCarryAnimation)
		ShoulderCarryPoseMesh->PlayAnimation(ShoulderCarryAnimation, true);
}

void ADimhallowCharacter::ApplyShoulderCarryPose(USkeletalMeshComponent* PoseMesh)
{
	if (ShoulderCarryAlpha <= 0.0f || !ShoulderCarryPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset() || !ShoulderCarryPoseMesh->GetSkeletalMeshAsset()) return;
	const TArray<FTransform>& Source = ShoulderCarryPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Source.Num() == 0 || Pose.Num() == 0) return;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FReferenceSkeleton& SourceSkeleton = ShoulderCarryPoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const bool bBody = PoseMesh == GetMesh();
	auto IsUnder = [&Skeleton](int32 Bone, int32 Top)
	{
		while (Bone != INDEX_NONE && Bone != Top) Bone = Skeleton.GetParentIndex(Bone);
		return Bone == Top && Top != INDEX_NONE;
	};
	// 3인칭 몸은 상체 전체를, 1인칭 팔은 두 팔만 덮습니다. 1인칭 머리까지 움직이면 거기 붙은 카메라가 흔들립니다.
	// 뼈는 이름으로 짝지어 1인칭 팔 메시의 뼈 순서가 달라도 맞게 읽습니다
	const TArray<FName> Roots = bBody ? TArray<FName>{ UseAnimationRootBone } : TArray<FName>{ TEXT("clavicle_l"), TEXT("clavicle_r") };
	for (const FName& RootName : Roots)
	{
		const int32 Root = Skeleton.FindBoneIndex(RootName);
		const int32 Parent = Root != INDEX_NONE ? Skeleton.GetParentIndex(Root) : INDEX_NONE;
		const int32 SourceParent = Parent != INDEX_NONE ? SourceSkeleton.FindBoneIndex(Skeleton.GetBoneName(Parent)) : INDEX_NONE;
		if (!Pose.IsValidIndex(Root) || !Pose.IsValidIndex(Parent) || !Source.IsValidIndex(SourceParent)) continue;
		// 모션의 자세를 부모 뼈 기준으로 옮겨 붙여, 걷는 다리와 골반 흔들림(1인칭은 몸통)은 그대로 씁니다
		const FTransform SourceToPose = Source[SourceParent].Inverse() * Pose[Parent];
		for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
		{
			if (!IsUnder(Bone, Root)) continue;
			const int32 SourceBone = SourceSkeleton.FindBoneIndex(Skeleton.GetBoneName(Bone));
			if (!Source.IsValidIndex(SourceBone)) continue;
			const FTransform Wanted = Source[SourceBone] * SourceToPose;
			Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Wanted.GetRotation(), ShoulderCarryAlpha).GetNormalized());
			Pose[Bone].SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Wanted.GetTranslation(), ShoulderCarryAlpha));
		}
	}
	// 어깨에 메는 아이템은 손이 아니라 어깨 위 자리에 올립니다. 손 소켓에서 떼어 이 몸에 직접 붙입니다
	const TSubclassOf<AItemBase> ItemClass = bBody ? ThirdPersonDisplayedItemClass : DisplayedItemClass;
	const AItemBase* Item = ItemClass ? ItemClass->GetDefaultObject<AItemBase>() : nullptr;
	UStaticMeshComponent* Held = bBody ? ThirdPersonHeldMesh.Get() : LocalHeldMesh.Get();
	if (!Item || !Item->IsShoulderCarry() || !Held || !Held->IsVisible()) return;
	if (Held->GetAttachParent() != PoseMesh || !Held->GetAttachSocketName().IsNone())
		Held->AttachToComponent(PoseMesh, FAttachmentTransformRules::KeepWorldTransform);
	FTransform OnShoulder = Item->GetShoulderCarryTransform() * FTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), GetShoulderSeat(PoseMesh));
	if (!bBody)
	{
		// 진짜 어깨 위는 내 눈에 보이지 않는 자리입니다. 내 화면에서만 물건을 시야 왼쪽 가장자리로 옮기고, 받친 두 팔도 같은 만큼 옮겨 손이 떨어지지 않게 합니다
		const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
		if (Pose.IsValidIndex(Head) && FirstPersonCameraComponent)
		{
			const FTransform MeshWorld = PoseMesh->GetComponentTransform();
			const FVector Eyes = MeshWorld.TransformPosition(Pose[Head].TransformPosition(FirstPersonCameraComponent->GetRelativeLocation()));
			const float ViewPitch = !IsLocallyControlled() && bSpectatedViewKnown ? SpectatedViewRotation.Pitch : GetBaseAimRotation().Pitch;
			const FTransform InView = Item->GetShoulderCarryViewTransform() * FTransform(FRotator(FRotator::NormalizeAxis(ViewPitch), GetActorRotation().Yaw, 0.0f), Eyes);
			const FTransform Shift = MeshWorld * OnShoulder.Inverse() * InView * MeshWorld.Inverse();
			for (const FName& RootName : Roots)
			{
				const int32 Root = Skeleton.FindBoneIndex(RootName);
				if (Root == INDEX_NONE) continue;
				for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
					if (IsUnder(Bone, Root)) Pose[Bone] = Pose[Bone] * Shift;
			}
			OnShoulder = InView;
		}
	}
	OnShoulder.SetScale3D(Held->GetComponentScale());
	Held->SetWorldTransform(OnShoulder);
}

float ADimhallowCharacter::GetItemUseMoveSpeed() const
{
	// 붕대를 감거나 구급상자로 치료하는 동안은 천천히 걷기만 됩니다. 사용 상태는 아이템이 모든 컴퓨터에 복제합니다
	const AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr;
	return Item && !bDowned ? Item->GetUseMoveSpeed() : -1.0f;
}

float ADimhallowCharacter::GetMapReadingMoveSpeed() const
{
	// 지도(M)를 펼쳐 보는 동안은 천천히 걷기만 됩니다. 펼친 상태는 모든 컴퓨터에 복제되어 이동 예측도 같습니다.
	return bReadingMap && !bDowned ? MapReadingMoveSpeed : -1.0f;
}

void ADimhallowCharacter::SetReadingMap(bool bReading)
{
	if (bReadingMap == bReading) return;
	bReadingMap = bReading;
	if (!HasAuthority()) ServerSetReadingMap(bReading);
}

void ADimhallowCharacter::ServerSetReadingMap_Implementation(bool bReading)
{
	bReadingMap = bReading;
}

void ADimhallowCharacter::UpdateDownedAnimation()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body) return;
	// 죽으면 기어가는 모션 대신 래그돌로 늘어지므로(OnRep_Dead) 모션을 다시 틀지 않습니다.
	// 동료 어깨에 메여 있는 동안은 기지 않고, 선 몸을 어깨 위에 접습니다(ApplyBodyPose)
	const bool bWantCrawl = bDowned && !bEscaped && !bRagdolled && !ShoulderCarrier && DownedCrawlAnimation;
	if (bWantCrawl != bPlayingCrawl)
	{
		bPlayingCrawl = bWantCrawl;
		// 기절 중에는 몸의 애니메이션 블루프린트 대신 모션 하나만 반복 재생합니다. 일어나면 원래 블루프린트로 돌아갑니다.
		// 1인칭 팔(ABP_FP_Copy)은 머리를 복사하지 않으므로, 내 시점 카메라는 아래에서 따로 내립니다.
		if (bPlayingCrawl) Body->PlayAnimation(DownedCrawlAnimation, true);
		else Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		ApplyDebugOrbitVisibility();
	}
	// 기어가는 몸의 머리 높이에 맞춰 카메라를 부드럽게 내립니다. 관전하는 동료도 이 카메라로 보므로 모든 컴퓨터에서 계산합니다.
	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
	DownedCameraAlpha = DownedCameraBlendTime > 0.f
		? FMath::FInterpConstantTo(DownedCameraAlpha, bPlayingCrawl ? 1.f : 0.f, DeltaSeconds, 1.f / DownedCameraBlendTime)
		: (bPlayingCrawl ? 1.f : 0.f);
	if (FirstPersonCameraComponent && FirstPersonCameraComponent->GetAttachParent())
	{
		// 카메라는 머리뼈에 붙어 있어 상대 좌표축이 머리 방향을 따릅니다. 월드 아래쪽을 머리 기준으로 바꿔 더합니다.
		const FTransform Socket = FirstPersonCameraComponent->GetAttachParent()->GetSocketTransform(FirstPersonCameraComponent->GetAttachSocketName());
		const FVector Drop = Socket.InverseTransformVectorNoScale(FVector(0.f, 0.f, -DownedCameraDrop * FMath::SmoothStep(0.f, 1.f, DownedCameraAlpha)));
		FirstPersonCameraComponent->SetRelativeLocation(CameraBaseRelativeLocation + Drop);
	}
	if (!bPlayingCrawl) return;
	// 제자리 모션이라 실제 이동 속도에 맞춰 재생 속도를 바꿉니다. 멈추면 모션도 멈춥니다.
	const float Speed = GetVelocity().Size2D();
	Body->SetPlayRate(FMath::Clamp(Speed / DownedCrawlAnimationSpeed, 0.f, DownedCrawlMaxPlayRate));
}

bool ADimhallowCharacter::CanBeSpectated() const
{
	// 아직 판에 남아 있는 동료(기절해 기어가는 사람 포함)를 관전합니다. 탈출했거나 죽었거나 나가는 중이면 뺍니다.
	return !bEscaped && !bDead && !bDisconnectDropPending && !IsActorBeingDestroyed() && ARoundState::IsPlaying(GetWorld());
}

void ADimhallowCharacter::RefreshSpectateView()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !IsLocallyControlled()) return;
	if (!bEscaped && !bDead)
	{
		SpectateTarget.Reset();
		if (PC->GetViewTarget() != this) PC->SetViewTarget(this);
		return;
	}
	const ADimhallowCharacter* Current = SpectateTarget.Get();
	if (!Current || !Current->CanBeSpectated()) CycleSpectateTarget(1);
}

void ADimhallowCharacter::CycleSpectateTarget(int32 Step)
{
	if (!bEscaped && !bDead) return;
	APlayerController* PC = Cast<APlayerController>(GetController());
	const AGameStateBase* State = GetWorld()->GetGameState();
	if (!PC || !State) return;
	// 다른 컴퓨터의 컨트롤러는 클라이언트에 없으므로 복제되는 PlayerState 목록에서 폰을 찾습니다.
	// 멀리 있어 복제되지 않은 동료는 목록에서 빠집니다.
	TArray<ADimhallowCharacter*> Candidates;
	for (const APlayerState* OtherState : State->PlayerArray)
	{
		ADimhallowCharacter* Other = OtherState ? OtherState->GetPawn<ADimhallowCharacter>() : nullptr;
		if (Other && Other != this && Other->CanBeSpectated()) Candidates.Add(Other);
	}
	if (Candidates.IsEmpty())
	{
		// 관전할 동료가 없으면 쓰러진 내 시점에 머뭅니다.
		SpectateTarget.Reset();
		if (PC->GetViewTarget() != this) PC->SetViewTarget(this);
		return;
	}
	const int32 CurrentIndex = Candidates.IndexOfByKey(SpectateTarget.Get());
	const int32 NextIndex = CurrentIndex == INDEX_NONE ? 0
		: (CurrentIndex + Step % Candidates.Num() + Candidates.Num()) % Candidates.Num();
	ADimhallowCharacter* Previous = SpectateTarget.Get();
	if (Previous == Candidates[NextIndex]) return;
	SpectateTarget = Candidates[NextIndex];
	PC->SetViewTargetWithBlend(Candidates[NextIndex], SpectateBlendTime);
	// 앞 사람 화면에 걸려 있던 암전(처형 등)은 걷어 냅니다. 화면에만 보이던 것들은 각 캐릭터가 틱에서 보는 사람이 바뀐 걸 알아채 맞춥니다
	if (Previous && PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
}

// Downed players die after BleedOutTime unless a medkit revives them first; the dead stay downed.
bool ADimhallowCharacter::IsOutOfPlay() const
{
    return bEscaped || bDowned || !ARoundState::IsPlaying(GetWorld());
}
bool ADimhallowCharacter::CanReviveSelf() const
{
	return !Executor && !ShoulderCarrier && MayGetUpAlone();
}

bool ADimhallowCharacter::MayGetUpAlone() const
{
	if (!bDowned || bDead || bEscaped || !Inventory) return false;
	// 탈출 리프트가 출발하면 아무도 되살아나지 못합니다. 이때도 참이면 남은 사람이 죽을 때까지 판이 끝나지 않습니다
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0) return false;
	for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
		if (Cast<AMedkitItem>(Inventory->GetSlotItem(Slot))) return true;
	return false;
}

bool ADimhallowCharacter::CanPlay() const
{
    return !IsOutOfPlay() && !bDisconnectDropPending && !IsActorBeingDestroyed();
}
bool ADimhallowCharacter::DownPlayer()
{
    if (!HasAuthority() || !CanPlay()) return false;
    if (auto* Health = FindComponentByClass<UHealthComponent>())
    {
        // Apply damage through the health component's existing delegate pathway.
        FDamageEvent Event;
        TakeDamage(Health->GetCurrentHealth(), Event, nullptr, nullptr);
    }
    else DownOnServer();
    return bDowned;
}

bool ADimhallowCharacter::KillPlayer()
{
    if (!HasAuthority() || bDead || bEscaped) return false;
    // Going down first keeps one death path: everything that reacts to being downed still runs.
    if (!bDowned && !DownPlayer()) return false;
    // No waiting for a medkit: the hand leaves nothing to revive.
    GetWorldTimerManager().ClearTimer(BleedOutTimer);
    DieOnServer();
    return bDead;
}

bool ADimhallowCharacter::CanMoveInCurrentState() const
{
	// 발전기를 수리하는 동안은 제자리에 있습니다. 그만두려면 E를 다시 누릅니다.
	// 가면을 떼어 주는 사람과 떼이는 사람은 서로 마주 본 채 제자리에 있습니다.
	return !bEscaped && !bDead && !bDisconnectDropPending && !RepairGenerator && !IsKnockedDown() && !IsHeldByMaskPull() && !IsActorBeingDestroyed() && ARoundState::IsPlaying(GetWorld());
}

bool ADimhallowCharacter::CanJumpInternal_Implementation() const
{
	return CanPlay() && !RepairGenerator && !IsHeldByMaskPull() && !IsKnockedDown() && Super::CanJumpInternal_Implementation();
}

bool ADimhallowCharacter::IsHeldByMaskPull() const
{
	if (PulledMask.IsValid()) return true;
	const AFaceClingerMonster* Mask = Cast<AFaceClingerMonster>(ClingingMask);
	return Mask && Mask->GetPuller() != nullptr;
}

void ADimhallowCharacter::UpdateMaskPull(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// 내가 떼고 있는 가면을 찾습니다. 떼는 사람은 모든 컴퓨터에 복제되므로 어디서나 같은 결과입니다.
	AFaceClingerMonster* Mask = nullptr;
	if (!IsOutOfPlay())
	{
		for (TActorIterator<AFaceClingerMonster> It(GetWorld()); It; ++It)
		{
			// 얼굴에서 떼는 중이거나, 뜯어낸 뒤 손에서 발버둥치는 동안 계속 쥐고 있습니다
			if ((It->GetPuller() == this && It->GetClingVictim()) || It->GetHolder() == this) { Mask = *It; break; }
		}
	}
	if (PulledMask.IsValid() && !Mask)
	{
		// 방금 끝났습니다. 거의 다 뗀 상태였으면 뜯겨 나간 것이고, 아니면 손을 놓은 것입니다.
		MaskPullEndTime = Now;
		bMaskPullRipped = MaskPullLastProgress > 0.9f;
	}
	PulledMask = Mask;
	// 떼는 동안은 두 사람 몸이 서로 막지 않아, 팔이 닿을 만큼 가까이 마주 섭니다. 끝나면 다시 서로 밀어냅니다.
	// 양쪽 모두 무시해야 합니다. 한쪽만 무시하면 겹친 몸을 풀려고 엔진이 피해자를 뒤로 밀어내 손이 가면에 닿지 않습니다
	ADimhallowCharacter* PullVictim = Mask ? Mask->GetClingVictim() : nullptr;
	if (MaskPullIgnoredVictim.Get() != PullVictim)
	{
		if (ADimhallowCharacter* Old = MaskPullIgnoredVictim.Get())
		{
			GetCapsuleComponent()->IgnoreActorWhenMoving(Old, false);
			Old->GetCapsuleComponent()->IgnoreActorWhenMoving(this, false);
		}
		if (PullVictim)
		{
			GetCapsuleComponent()->IgnoreActorWhenMoving(PullVictim, true);
			PullVictim->GetCapsuleComponent()->IgnoreActorWhenMoving(this, true);
		}
		MaskPullIgnoredVictim = PullVictim;
	}

	if (Mask)
	{
		// 시작하면 손을 뻗어 가면 가장자리를 쥡니다. 쥐는 시간은 떼는 데 걸리는 시간과 상관없이 같습니다.
		// 뜯어내 손에 들고 있는 동안은 끝까지 쥐고 있습니다
		const bool bHolding = Mask->GetHolder() == this;
		MaskPullAlpha = bHolding ? 1.0f : FMath::SmoothStep(0.0f, 1.0f, Mask->GetPullElapsed() / FMath::Max(Mask->GetPullGripTime(), 0.05f));
		MaskPullLastProgress = bHolding ? 1.0f : Mask->GetPullProgress();
		FVector A, B;
		if (Mask->GetGripPoints(A, B))
		{
			// 내 왼쪽에 있는 가장자리를 왼손이 잡습니다.
			const bool bAOnRight = FVector::DotProduct(A - B, GetActorRightVector()) > 0.0f;
			MaskPullLastGrip[0] = bAOnRight ? B : A;
			MaskPullLastGrip[1] = bAOnRight ? A : B;
		}
		FVector Front, Across, Up;
		if (Mask->GetMaskAxes(Front, Across, Up))
		{
			MaskPullLastAxes[0] = Front;
			MaskPullLastAxes[1] = Across;
		}
		// 잡아당길 때마다 몸을 뒤로 젖힙니다. 쥐고 있는 동안에도 조금은 버팁니다.
		MaskPullLean = MaskPullLeanBack * (0.25f + 0.75f * Mask->GetPullTug()) * MaskPullAlpha;

		// 피해자 앞 정해진 자리로 미끄러져 섭니다. 서버와 내 컴퓨터가 같은 자리로 옮겨 위치 보정이 거의 없습니다.
		if (!bHolding && (HasAuthority() || IsLocallyControlled()))
		{
			FVector Spot = Mask->GetPullSpot();
			Spot.Z = GetActorLocation().Z;
			const FVector Step = FMath::VInterpConstantTo(GetActorLocation(), Spot, DeltaSeconds, MaskPullStepSpeed);
			if (!Step.Equals(GetActorLocation(), 0.1f)) SetActorLocation(Step, true);
		}
	}
	else
	{
		// 끝난 뒤: 뜯어냈으면 손이 가면과 함께 뒤로 튕기고 몸이 크게 젖혀지며, 놓았으면 손이 그냥 내려갑니다.
		const float Since = Now - MaskPullEndTime;
		const float Duration = bMaskPullRipped ? MaskPullRipTime : MaskPullLetGoTime;
		const float Fade = Since < Duration ? 1.0f - FMath::SmoothStep(0.0f, 1.0f, Since / Duration) : 0.0f;
		MaskPullAlpha = FMath::Min(MaskPullAlpha, Fade);
		MaskPullLean = bMaskPullRipped && Since < Duration ? MaskPullLeanBack * 1.4f * FMath::Sin(PI * Since / Duration) : FMath::Min(MaskPullLean, MaskPullLeanBack * Fade);
	}

	// 1인칭 팔은 벽을 뚫지 않게 카메라 쪽으로 눌러 그려(FirstPersonScale) 늘 세상보다 앞에 보입니다.
	// 가면을 쥐는 동안은 그 눌림을 풀어, 가면 뒤로 넣은 손가락이 가면에 가려지게 합니다.
	// 1인칭 팔의 시야각도 화면과 같게 맞춰, 팔이 3인칭 몸과 똑같은 자리·크기로 그려지게 합니다(손 자리를 화면 기준으로 당기는 보정도 함께 없어짐).
	if (IsViewedInFirstPersonHere() && FirstPersonCameraComponent)
	{
		if (DefaultFirstPersonScale < 0.0f)
		{
			DefaultFirstPersonScale = FirstPersonCameraComponent->FirstPersonScale;
			DefaultFirstPersonFieldOfView = FirstPersonCameraComponent->FirstPersonFieldOfView;
		}
		FirstPersonCameraComponent->FirstPersonScale = FMath::Lerp(DefaultFirstPersonScale, 1.0f, MaskPullAlpha);
		FirstPersonCameraComponent->FirstPersonFieldOfView = FMath::Lerp(DefaultFirstPersonFieldOfView, FirstPersonCameraComponent->FieldOfView, MaskPullAlpha);
	}

	// 떼이는 사람: 잡아당기는 동안 숙였던 몸이 펴지고, 놓으면 다시 숙입니다.
	const AFaceClingerMonster* MaskOnMe = Cast<AFaceClingerMonster>(ClingingMask);
	// 가면이 뜯겨 나간 뒤에는 쥐어뜯던 모션이 다 빠질 때까지 펴진 자세를 유지합니다. 먼저 풀면 숙인 자세가 잠깐 다시 드러나 웅크린 것처럼 보입니다
	const bool bKeepUpright = (MaskOnMe && MaskOnMe->GetPuller()) || (!ClingingMask && MaskClawAlpha > 0.0f && MaskPulledUpright > 0.0f);
	MaskPulledUpright = FMath::FInterpConstantTo(MaskPulledUpright, bKeepUpright ? 1.0f : 0.0f, DeltaSeconds, 1.0f / FMath::Max(MaskPullLetGoTime, 0.05f));

	// 서로 마주 봅니다. 떼는 사람은 가면을, 떼이는 사람은 떼어 주는 사람을 향합니다.
	if (IsLocallyControlled() && GetController())
	{
		FVector Target = FVector::ZeroVector;
		// 손에 들고 발버둥치는 동안은 시선을 돌리지 않습니다. 아래로 든 가면을 따라 고개를 숙여 얼굴을 들이대지 않게 합니다
		if (Mask && Mask->GetHolder() != this) Target = (MaskPullLastGrip[0] + MaskPullLastGrip[1]) * 0.5f;
		else if (const AFaceClingerMonster* OnMe = Cast<AFaceClingerMonster>(ClingingMask); OnMe && OnMe->GetPuller()) Target = OnMe->GetPuller()->GetPawnViewLocation();
		if (!Target.IsZero())
		{
			const FRotator Want = (Target - GetPawnViewLocation()).Rotation();
			GetController()->SetControlRotation(FMath::RInterpTo(GetController()->GetControlRotation(), Want, DeltaSeconds, MaskPullTurnSpeed));
		}
	}
}

bool ADimhallowCharacter::MakeGripRotation(const USkeletalMeshComponent* PoseMesh, bool bLeft, const FVector& FingerWant, const FVector& PalmToward, FQuat& OutRotation)
{
	// 손가락과 손바닥이 향할 방향(PoseMesh 시선 공간)을 손뼈 회전으로 바꿉니다.
	// 뼈의 손가락·손바닥 방향은 기준 자세의 손가락 뿌리 자리에서 구해, 뼈대의 축 방향에 상관없이 맞습니다
	const FVector PalmWant = (PalmToward - FingerWant * FVector::DotProduct(PalmToward, FingerWant)).GetSafeNormal();
	if (!PoseMesh || !PoseMesh->GetSkeletalMeshAsset() || FingerWant.IsNearlyZero() || PalmWant.IsNearlyZero()) return false;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	auto RefComponent = [&](const TCHAR* Bone, FTransform& Out)
	{
		const int32 Index = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("%s_%s"), Bone, bLeft ? TEXT("l") : TEXT("r"))));
		if (Index == INDEX_NONE) return false;
		Out = FTransform::Identity;
		for (int32 Up = Index; Up != INDEX_NONE; Up = Skeleton.GetParentIndex(Up)) Out = Out * Skeleton.GetRefBonePose()[Up];
		return true;
	};
	FTransform HandRef, MiddleRef, IndexRef, PinkyRef;
	if (!RefComponent(TEXT("hand"), HandRef) || !RefComponent(TEXT("middle_01"), MiddleRef) || !RefComponent(TEXT("index_01"), IndexRef) || !RefComponent(TEXT("pinky_01"), PinkyRef)) return false;
	const FVector FingerLocal = HandRef.GetRotation().UnrotateVector(MiddleRef.GetLocation() - HandRef.GetLocation()).GetSafeNormal();
	const FVector AcrossLocal = HandRef.GetRotation().UnrotateVector(PinkyRef.GetLocation() - IndexRef.GetLocation()).GetSafeNormal();
	// 손바닥 쪽: 오른손은 (검지→새끼) × 손가락, 왼손은 그 반대입니다
	const FVector PalmLocal = (bLeft ? FVector::CrossProduct(FingerLocal, AcrossLocal) : FVector::CrossProduct(AcrossLocal, FingerLocal)).GetSafeNormal();
	OutRotation = FRotationMatrix::MakeFromXZ(FingerWant, PalmWant).ToQuat() * FRotationMatrix::MakeFromXZ(FingerLocal, PalmLocal).ToQuat().Inverse();
	return true;
}

void ADimhallowCharacter::ApplyMaskPullArms(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha)
{
	const int32 Head = PoseMesh->GetBoneIndex(TEXT("head"));
	// 아직 한 번도 가면 가장자리를 찾지 못했으면 손을 보낼 곳이 없습니다.
	if (!PoseMesh->GetComponentSpaceTransforms().IsValidIndex(Head) || MaskPullLastGrip[0].IsZero()) return;
	const FVector EyeOffset = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetRelativeLocation() : FVector::ZeroVector;
	const FVector Eye = PoseMesh->GetComponentSpaceTransforms()[Head].TransformPosition(EyeOffset);
	auto FromEyes = [&](const FVector& World) { return Look.UnrotateVector(PoseMesh->GetComponentTransform().InverseTransformPosition(World) - Eye); };
	// 1인칭 팔은 다른 시야각으로 그려지므로, 수리할 때처럼 화면에서 손이 가면 위에 보이도록 자리를 줄여 보냅니다.
	const bool bFirstPersonArms = PoseMesh == FirstPersonMesh && FirstPersonCameraComponent;
	const FTransform View = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetComponentTransform() : FTransform::Identity;
	const float Spread = bFirstPersonArms && FirstPersonCameraComponent->bEnableFirstPersonFieldOfView
		? FMath::Tan(FMath::DegreesToRadians(FirstPersonCameraComponent->FieldOfView * 0.5f))
			/ FMath::Tan(FMath::DegreesToRadians(FirstPersonCameraComponent->FirstPersonFieldOfView * 0.5f)) : 1.0f;
	auto ToFirstPersonSpace = [&](const FVector& World)
	{
		FVector Local = View.InverseTransformPositionNoScale(World);
		Local.Y /= Spread;
		Local.Z /= Spread;
		return View.TransformPositionNoScale(Local);
	};
	const AFaceClingerMonster* Mask = PulledMask.Get();
	const float Tug = Mask ? Mask->GetPullTug() : 0.0f;
	// 끝난 뒤 손이 날아가는 정도, 0에서 1
	const float Duration = bMaskPullRipped ? MaskPullRipTime : MaskPullLetGoTime;
	const float Fly = Mask ? 0.0f : FMath::Clamp((GetWorld()->GetTimeSeconds() - MaskPullEndTime) / Duration, 0.0f, 1.0f);
	const float FlyOut = FMath::Sin(Fly * PI * 0.5f);
	// 두 손 자리를 먼저 정합니다. 손바닥 방향을 다른 손 쪽으로 잡기 위해서입니다
	FVector Hands[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		FVector World = MaskPullLastGrip[Side];
		if (!Mask)
		{
			// 뜯어냈으면 두 손이 가면을 쥔 채 뒤로, 조금 위로 튕겨 나갑니다. 놓았으면 아래로 떨어집니다.
			World += bMaskPullRipped
				? (-GetActorForwardVector() * MaskPullRipDistance + FVector::UpVector * 10.0f + GetActorRightVector() * (bLeft ? -8.0f : 8.0f)) * FlyOut
				: (-GetActorForwardVector() * 8.0f - FVector::UpVector * 20.0f) * FlyOut;
		}
		Hands[Side] = FromEyes(bFirstPersonArms ? ToFirstPersonSpace(World) : World);
		if (bFirstPersonArms) Hands[Side].X -= MaskPullArmPullBack;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		const FVector Hand = Hands[Side];
		PlayerBodyPose::FArmSettings Arm;
		Arm.bLeft = bLeft;
		Arm.EyeOffset = EyeOffset;
		Arm.HandOffset = Hand;
		Arm.ElbowHint = bLeft ? MaskPullElbowHintLeft : MaskPullElbowHintRight;
		// 가면 옆을 감싸 쥐는 손: 손가락은 어깨에서 손으로 뻗은 방향을 따라 앞을 보되 가면 쪽으로 조금 감기고,
		// 손바닥은 다른 손(가면 가운데) 쪽을 봅니다. 뼈의 손가락·손바닥 방향은 기준 자세에서 구해, 뼈대 축 방향에 상관없이 맞습니다
		// 손 방향은 가면 축에 고정합니다: 네 손가락은 가면 앞면에서 얼굴 쪽(가면 안쪽)으로 들어가고, 손바닥은 가면 가운데를 봅니다.
		// 가면이 기울거나 돌아도 손이 가면에 붙은 채 같이 돕니다
		auto ToLook = [&](const FVector& WorldDir) { return Look.UnrotateVector(PoseMesh->GetComponentTransform().InverseTransformVectorNoScale(WorldDir)).GetSafeNormal(); };
		const FVector GripMiddle = (MaskPullLastGrip[0] + MaskPullLastGrip[1]) * 0.5f;
		const float SideSign = FVector::DotProduct(MaskPullLastGrip[Side] - GripMiddle, MaskPullLastAxes[1]) >= 0.0f ? 1.0f : -1.0f;
		const FVector Inward = ToLook(-MaskPullLastAxes[1] * SideSign);
		const FVector Into = ToLook(-MaskPullLastAxes[0]);
		const FVector FingerWant = (Into + Inward * MaskPullFingerWrap).GetSafeNormal();
		FQuat Grip;
		if (MakeGripRotation(PoseMesh, bLeft, FingerWant, Inward, Grip))
			Arm.HandRotation = Grip * (bLeft ? MaskPullHandRotationLeft : MaskPullHandRotationRight).Quaternion();
		// 엄지를 뺀 네 손가락은 가면 가장자리를 돌아 안쪽(얼굴과 가면 사이)으로 깊이 말아 넣고, 엄지는 가면 앞면에 눌러 대 옆을 움켜쥡니다.
		// 잡아당길 때마다 더 꽉 쥐고, 손을 놓으면 손가락이 풀립니다.
		float Release = 0.0f;
		if (!Mask) Release = bMaskPullRipped ? FMath::SmoothStep(0.5f, 1.0f, Fly) : Fly;
		const FVector Tight = MaskPullFingerJointCurl + FVector(MaskPullYankTighten * Tug);
		Arm.FingerJointCurl = FMath::Lerp(Tight, FVector(RepairFingerOpen), Release);
		Arm.ThumbCurl = FMath::Lerp(MaskPullThumbCurl, RepairFingerOpen * 0.5f, Release);
		Arm.ThumbRootRotation = FQuat::Slerp((bLeft ? MaskPullThumbRootLeft : MaskPullThumbRootRight).Quaternion(), FQuat::Identity, Release);
		Arm.MaxStretch = bFirstPersonArms ? 1.15f : 1.25f;
		PlayerBodyPose::ApplyArm(PoseMesh, Look, Arm, Alpha);
	}
}

void ADimhallowCharacter::UpdateMaskClaw(float DeltaSeconds)
{
	const bool bWant = ClingingMask && MaskClawAnimation && !IsOutOfPlay();
	// 가면이 붙고 떨어질 때 손에 든 아이템을 숨기고 다시 보입니다(모든 컴퓨터)
	if (bMaskEmptiedHands != (ClingingMask != nullptr))
	{
		bMaskEmptiedHands = ClingingMask != nullptr;
		RefreshLocalHeldItem();
	}
	MaskClawAlpha = FMath::FInterpConstantTo(MaskClawAlpha, bWant ? 1.0f : 0.0f, DeltaSeconds, 1.0f / FMath::Max(MaskClawBlendTime, KINDA_SMALL_NUMBER));
	if (GetNetMode() == NM_DedicatedServer || !GetMesh() || !GetMesh()->GetSkeletalMeshAsset()) return;

	// 숨긴 복제 몸이 모션을 돌리고, 몸은 그 자세를 읽어 상체에만 덮습니다. 처음 필요할 때 만듭니다
	if (MaskClawAlpha > 0.0f && !MaskClawPoseMesh)
	{
		MaskClawPoseMesh = NewObject<USkeletalMeshComponent>(this, TEXT("MaskClawPoseMesh"));
		// hung off the capsule, not the body: a child of the body ticks after it, while the body has to wait for this copy's
		// pose, so the two would wait on each other and the engine warned about it every frame. Only its pose is read, never its place
		MaskClawPoseMesh->SetupAttachment(GetCapsuleComponent());
		MaskClawPoseMesh->SetSkeletalMeshAsset(GetMesh()->GetSkeletalMeshAsset());
		MaskClawPoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MaskClawPoseMesh->SetHiddenInGame(true);
		MaskClawPoseMesh->SetCastShadow(false);
		MaskClawPoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		MaskClawPoseMesh->RegisterComponent();
		// 몸이 이 복제의 자세를 읽으므로 복제가 먼저 계산되게 합니다
		GetMesh()->AddTickPrerequisiteComponent(MaskClawPoseMesh);
	}
	if (!MaskClawPoseMesh) return;
	const bool bPlaying = MaskClawPoseMesh->IsPlaying() && MaskClawPoseMesh->GetSingleNodeInstance() && MaskClawPoseMesh->GetSingleNodeInstance()->GetAnimationAsset() == MaskClawAnimation;
	if (MaskClawAlpha > 0.0f && !bPlaying)
	{
		MaskClawPoseMesh->PlayAnimation(MaskClawAnimation, true);
	}
	else if (MaskClawAlpha <= 0.0f && MaskClawPoseMesh->IsPlaying())
	{
		MaskClawPoseMesh->Stop();
	}
}

void ADimhallowCharacter::UpdateUseAnimation()
{
	UseAnimAlpha = 0.0f;
	const AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr;
	UAnimSequenceBase* Anim = nullptr;
	float Time = 0.0f;
	float Alpha = 0.0f;
	if (GetNetMode() == NM_DedicatedServer || !Item || !GetMesh() || !GetMesh()->GetSkeletalMeshAsset() || IsOutOfPlay()
		|| !Item->GetUseBodyAnimation(Anim, Time, Alpha) || !Anim || Alpha <= 0.0f) return;
	// 숨긴 복제 몸이 모션의 이 순간 자세를 잡고, 몸은 그 자세를 읽어 상체에 덮습니다(가면 쥐어뜯기와 같은 방식)
	if (!UseAnimPoseMesh)
	{
		UseAnimPoseMesh = NewObject<USkeletalMeshComponent>(this, TEXT("UseAnimPoseMesh"));
		// 몸의 자식이면 몸보다 늦게 계산돼 서로 기다리게 되므로 캡슐에 붙입니다. 자세만 읽고 위치는 쓰지 않습니다
		UseAnimPoseMesh->SetupAttachment(GetCapsuleComponent());
		UseAnimPoseMesh->SetSkeletalMeshAsset(GetMesh()->GetSkeletalMeshAsset());
		UseAnimPoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UseAnimPoseMesh->SetHiddenInGame(true);
		UseAnimPoseMesh->SetCastShadow(false);
		UseAnimPoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		UseAnimPoseMesh->RegisterComponent();
		GetMesh()->AddTickPrerequisiteComponent(UseAnimPoseMesh);
	}
	UAnimSingleNodeInstance* Single = UseAnimPoseMesh->GetSingleNodeInstance();
	if (!Single || Single->GetAnimationAsset() != Anim)
	{
		UseAnimPoseMesh->PlayAnimation(Anim, false);
		Single = UseAnimPoseMesh->GetSingleNodeInstance();
	}
	// 시간은 아이템이 정하므로 스스로 흐르지 않게 멈춰 두고 자리만 옮깁니다
	if (Single)
	{
		Single->SetPlaying(false);
		Single->SetPosition(Time, false);
	}
	UseAnimAlpha = Alpha;
}

void ADimhallowCharacter::ApplyUseAnimationPose(USkeletalMeshComponent* PoseMesh)
{
	if (UseAnimAlpha <= 0.0f || !UseAnimPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset() || !CanPlay() || IsBeingExecuted()) return;
	const TArray<FTransform>& Source = UseAnimPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Source.Num() != Pose.Num() || Source.Num() == 0) return;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Root = Skeleton.FindBoneIndex(UseAnimationRootBone);
	const int32 Parent = Root != INDEX_NONE ? Skeleton.GetParentIndex(Root) : INDEX_NONE;
	const int32 Hand = Skeleton.FindBoneIndex(TEXT("hand_r"));
	if (!Pose.IsValidIndex(Root) || !Pose.IsValidIndex(Parent)) return;
	auto IsUnder = [&Skeleton](int32 Bone, int32 Top)
	{
		while (Bone != INDEX_NONE && Bone != Top) Bone = Skeleton.GetParentIndex(Bone);
		return Bone == Top && Top != INDEX_NONE;
	};
	// 오른손 손가락은 아이템을 쥔 모양 그대로 손을 따라가게, 덮기 전 손에 대한 자리를 기억해 둡니다
	const FTransform OldHand = Pose.IsValidIndex(Hand) ? Pose[Hand] : FTransform::Identity;
	// 모션의 상체를 골반 기준으로 옮겨 붙여, 걷는 다리와 골반 흔들림은 몸 것을 그대로 씁니다
	const FTransform SourceToBody = Source[Parent].Inverse() * Pose[Parent];
	const float Alpha = UseAnimAlpha;
	TArray<TPair<int32, FTransform>> Fingers;
	for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
	{
		if (!IsUnder(Bone, Root)) continue;
		if (Hand != INDEX_NONE && Bone != Hand && IsUnder(Bone, Hand))
		{
			Fingers.Emplace(Bone, Pose[Bone].GetRelativeTransform(OldHand));
			continue;
		}
		const FTransform Wanted = Source[Bone] * SourceToBody;
		Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Wanted.GetRotation(), Alpha).GetNormalized());
		Pose[Bone].SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Wanted.GetTranslation(), Alpha));
	}
	for (const TPair<int32, FTransform>& Finger : Fingers) Pose[Finger.Key] = Finger.Value * Pose[Hand];
}

void ADimhallowCharacter::ApplyMaskClawPose(USkeletalMeshComponent* PoseMesh)
{
	if (MaskClawAlpha <= 0.0f || !MaskClawPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset()) return;
	const TArray<FTransform>& Source = MaskClawPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Source.Num() != Pose.Num()) return;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Root = Skeleton.FindBoneIndex(MaskClawRootBone);
	const int32 Parent = Root != INDEX_NONE ? Skeleton.GetParentIndex(Root) : INDEX_NONE;
	if (!Pose.IsValidIndex(Root) || !Pose.IsValidIndex(Parent)) return;

	// 모션의 상체를 골반 기준으로 옮겨 붙여, 걷는 다리와 골반 흔들림은 몸 것을 그대로 씁니다
	const FTransform SourceToBody = Source[Parent].Inverse() * Pose[Parent];
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, MaskClawAlpha);
	// 동료가 가면을 잡아당기는 동안에는 숙였던 상체가 끌려 올라와 얼굴(가면)이 앞을 봅니다. 그 기준이 될 걷기 모션의 가슴 방향입니다
	const int32 UprightChest = Skeleton.FindBoneIndex(TEXT("spine_05"));
	const FQuat BodyChest = Pose.IsValidIndex(UprightChest) ? Pose[UprightChest].GetRotation() : FQuat::Identity;
	// 목과 머리도 걷기 모션의 곧은 방향을 기억해 둡니다. 떼는 동안은 쥐어뜯는 모션이 고개를 끄덕이지 못하게 여기에 고정합니다
	const int32 UprightNeck = Skeleton.FindBoneIndex(TEXT("neck_01"));
	const int32 UprightHead = Skeleton.FindBoneIndex(TEXT("head"));
	const FQuat BodyNeck = Pose.IsValidIndex(UprightNeck) ? Pose[UprightNeck].GetRotation() : FQuat::Identity;
	const FQuat BodyHead = Pose.IsValidIndex(UprightHead) ? Pose[UprightHead].GetRotation() : FQuat::Identity;
	for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
	{
		// 본 순서는 부모가 자식보다 앞이라, 루트 아래인지는 부모를 따라 올라가 확인합니다
		int32 Up = Bone;
		while (Up != INDEX_NONE && Up != Root) Up = Skeleton.GetParentIndex(Up);
		if (Up != Root) continue;
		const FTransform Wanted = Source[Bone] * SourceToBody;
		FTransform Blended = Pose[Bone];
		Blended.SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Wanted.GetRotation(), Alpha).GetNormalized());
		Blended.SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Wanted.GetTranslation(), Alpha));
		Pose[Bone] = Blended;
	}
	if (MaskPulledUpright > 0.0f && Pose.IsValidIndex(UprightChest))
	{
		// 상체 전체를 허리(모션 루트)에서 돌려, 숙인 가슴을 걷기 자세의 곧은 가슴 쪽으로 되돌립니다. 팔과 머리는 따라 올라옵니다
		const FQuat Lift = FQuat::Slerp(FQuat::Identity, (BodyChest * Pose[UprightChest].GetRotation().Inverse()).GetNormalized(), FMath::SmoothStep(0.0f, 1.0f, MaskPulledUpright));
		const FVector Pivot = Pose[Root].GetLocation();
		for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
		{
			int32 Up = Bone;
			while (Up != INDEX_NONE && Up != Root) Up = Skeleton.GetParentIndex(Up);
			if (Up != Root) continue;
			Pose[Bone].SetLocation(Pivot + Lift.RotateVector(Pose[Bone].GetLocation() - Pivot));
			Pose[Bone].SetRotation((Lift * Pose[Bone].GetRotation()).GetNormalized());
		}
		// 뼈 하나를 제자리에서 돌리고 그 아래 뼈들을 같이 옮깁니다
		auto TurnFrom = [&](int32 From, const FQuat& Turn)
		{
			const FVector Pivot = Pose[From].GetLocation();
			for (int32 Bone = From; Bone < Pose.Num(); ++Bone)
			{
				int32 Up = Bone;
				while (Up != INDEX_NONE && Up != From) Up = Skeleton.GetParentIndex(Up);
				if (Up != From) continue;
				Pose[Bone].SetLocation(Pivot + Turn.RotateVector(Pose[Bone].GetLocation() - Pivot));
				Pose[Bone].SetRotation((Turn * Pose[Bone].GetRotation()).GetNormalized());
			}
		};
		const float Hold = FMath::SmoothStep(0.0f, 1.0f, MaskPulledUpright);
		// 쥐어뜯는 모션은 고개를 숙였다 들었다 하므로, 떼는 동안은 목·머리를 걷기 모션의 곧은 방향으로 고정합니다.
		// 고개가 숙여지면 가면이 기울어 그 뒤에 숨은 떼는 사람 손가락이 드러납니다
		if (Pose.IsValidIndex(UprightNeck)) TurnFrom(UprightNeck, FQuat::Slerp(FQuat::Identity, (BodyNeck * Pose[UprightNeck].GetRotation().Inverse()).GetNormalized(), Hold));
		if (Pose.IsValidIndex(UprightHead)) TurnFrom(UprightHead, FQuat::Slerp(FQuat::Identity, (BodyHead * Pose[UprightHead].GetRotation().Inverse()).GetNormalized(), Hold));
		// 가면이 앞으로 끌려가므로 고개를 목에서 조금 들어 올립니다. 머리에 붙은 가면이 같이 들립니다
		if (Pose.IsValidIndex(UprightNeck) && MaskPulledHeadLift > 0.0f)
		{
			const FQuat MeshToActor = PoseMesh->GetComponentQuat().Inverse() * GetActorQuat();
			TurnFrom(UprightNeck, (MeshToActor * FRotator(MaskPulledHeadLift * Hold, 0.0f, 0.0f).Quaternion() * MeshToActor.Inverse()).GetNormalized());
		}
	}
	// 모션의 손은 머리 위를 잡으므로, 어깨에서 팔을 아래로 내리고 팔꿈치를 더 굽혀 손을 얼굴(가면) 높이로 가져옵니다.
	// 팔꿈치 굽힘은 조금씩 흔들어 가면을 쥐어뜯는 느낌을 줍니다. 손목·손바닥은 모션 그대로입니다
	const int32 Chest = Skeleton.FindBoneIndex(TEXT("spine_05"));
	if (Pose.IsValidIndex(Chest))
	{
		FTransform ChestRest = FTransform::Identity;
		for (int32 Bone = Chest; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) ChestRest = ChestRest * Skeleton.GetRefBonePose()[Bone];
		// 가슴 기준 앞(+Y)과 위(+Z), 기준 자세에서 가슴이 돈 만큼 같이 돌립니다
		const FQuat ChestTurn = Pose[Chest].GetRotation() * ChestRest.GetRotation().Inverse();
		const float Now = GetWorld()->GetTimeSeconds();
		// 뼈 하나를 제자리에서 돌리고 아래 뼈들을 같이 옮깁니다
		auto TurnBone = [&](int32 Bone, const FQuat& Turn)
		{
			const FTransform Before = Pose[Bone];
			FTransform After = Before;
			After.SetRotation((Turn * Before.GetRotation()).GetNormalized());
			for (int32 Child = Bone + 1; Child < Pose.Num(); ++Child)
			{
				int32 Up = Skeleton.GetParentIndex(Child);
				while (Up != INDEX_NONE && Up != Bone) Up = Skeleton.GetParentIndex(Up);
				if (Up == Bone)
				{
					const FVector Offset = Pose[Child].GetLocation() - Before.GetLocation();
					Pose[Child].SetLocation(Before.GetLocation() + Turn.RotateVector(Offset));
					Pose[Child].SetRotation((Turn * Pose[Child].GetRotation()).GetNormalized());
				}
			}
			Pose[Bone] = After;
		};
		for (const bool bLeft : { true, false })
		{
			const TCHAR* Side = bLeft ? TEXT("l") : TEXT("r");
			const int32 Upper = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("upperarm_%s"), Side)));
			const int32 Lower = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("lowerarm_%s"), Side)));
			const int32 Hand = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("hand_%s"), Side)));
			if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Lower) || !Pose.IsValidIndex(Hand)) continue;
			// 어깨: 위팔이 어느 쪽을 보든 그 방향을 가슴 기준 아래쪽으로 곧장 꺾어 팔꿈치를 내립니다(아래를 지나치지는 않음)
			const FVector Down = ChestTurn.RotateVector(-FVector::ZAxisVector);
			const FVector UpperAim = (Pose[Lower].GetLocation() - Pose[Upper].GetLocation()).GetSafeNormal();
			const FVector DropAxis = FVector::CrossProduct(UpperAim, Down).GetSafeNormal();
			if (!DropAxis.IsNearlyZero())
			{
				const float Room = FMath::Acos(FMath::Clamp(FVector::DotProduct(UpperAim, Down), -1.0f, 1.0f));
				const float Drop = FMath::Min(FMath::DegreesToRadians(MaskClawShoulderDrop), Room) * Alpha;
				TurnBone(Upper, FQuat(DropAxis, Drop));
			}
			// 팔꿈치: 지금 굽은 면 그대로 더 굽힙니다
			const FVector UpperDir = (Pose[Lower].GetLocation() - Pose[Upper].GetLocation()).GetSafeNormal();
			const FVector ForeDir = (Pose[Hand].GetLocation() - Pose[Lower].GetLocation()).GetSafeNormal();
			const FVector Hinge = FVector::CrossProduct(UpperDir, ForeDir).GetSafeNormal();
			if (!Hinge.IsNearlyZero())
			{
				const float Scratch = MaskClawScratch * FMath::Sin(Now * MaskClawScratchRate * 2.0f * PI + (bLeft ? 0.0f : 1.9f));
				TurnBone(Lower, FQuat(Hinge, FMath::DegreesToRadians((MaskClawElbowBend + Scratch) * Alpha)));
			}
			// 손목: 손가락 끝을 얼굴(가면 가운데) 쪽으로 조금만 돌립니다. 가장 작은 회전만 써서 손바닥 비틀림은 모션 그대로입니다
			const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
			const int32 Middle1 = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("middle_01_%s"), Side)));
			if (Pose.IsValidIndex(Head) && Middle1 != INDEX_NONE && MaskClawWristTurn > 0.0f)
			{
				FTransform HandRef = FTransform::Identity, MiddleRef = FTransform::Identity, HeadRef = FTransform::Identity;
				for (int32 Bone = Hand; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) HandRef = HandRef * Skeleton.GetRefBonePose()[Bone];
				for (int32 Bone = Middle1; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) MiddleRef = MiddleRef * Skeleton.GetRefBonePose()[Bone];
				for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) HeadRef = HeadRef * Skeleton.GetRefBonePose()[Bone];
				const FVector FingerLocal = HandRef.InverseTransformPosition(MiddleRef.GetLocation()).GetSafeNormal();
				const FQuat HeadTurn = Pose[Head].GetRotation() * HeadRef.GetRotation().Inverse();
				// 얼굴 가운데: 머리 뼈에서 앞으로 10, 위로 6 cm
				const FVector Face = Pose[Head].GetLocation() + HeadTurn.RotateVector(FVector(0.0f, 10.0f, 6.0f));
				const FVector Finger = Pose[Hand].GetRotation().RotateVector(FingerLocal);
				const FVector ToFace = (Face - Pose[Hand].GetLocation()).GetSafeNormal();
				const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Finger, ToFace), -1.0f, 1.0f));
				const FVector Axis = FVector::CrossProduct(Finger, ToFace).GetSafeNormal();
				if (!Axis.IsNearlyZero() && !FingerLocal.IsNearlyZero())
				{
					const FQuat Turn(Axis, FMath::Min(Angle, FMath::DegreesToRadians(MaskClawWristTurn)) * Alpha);
					TurnBone(Hand, Turn);
				}
			}
		}
	}
	// 머리에 붙은 가면처럼 뼈에 붙은 것들은 바뀐 자세를 다시 따라가게 합니다. 안 하면 숙인 머리를 두고 제자리에 떠 있습니다
	PoseMesh->UpdateChildTransforms();
}

float ADimhallowCharacter::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const UHealthComponent* Health = FindComponentByClass<UHealthComponent>();
	const float Before = Health ? Health->GetCurrentHealth() : 0.0f;
	const float Actual = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
	// 동료의 총이나 쇠지렛대에 맞으면 쓰러졌다가 일어납니다. 체력이 0이 되면 이 대신 기절하고,
	// 쓰러져 있는 동안 또 맞으면 체력만 깎입니다. 산탄 여러 발은 한 번에 들어오므로 한 번만 쓰러집니다
	const APawn* By = EventInstigator ? EventInstigator->GetPawn() : nullptr;
	if (HasAuthority() && Health && Health->GetCurrentHealth() < Before && !Health->IsDead() && Cast<ADimhallowCharacter>(By) && By != this
		&& !bDowned && !bDead && !bEscaped && !Executor && !IsKnockedDown())
	{
		StartKnockDown();
	}
	// 괴물에게 맞고 버티면 내 화면 가장자리에 피가 번집니다(사운드 시커가 처형 대신 때릴 때)
	if (HasAuthority() && Health && Health->GetCurrentHealth() < Before && !Health->IsDead() && Cast<AMonsterBase>(DamageCauser) && !Executor)
	{
		ClientMonsterHitBlood();
	}
	return Actual;
}

void ADimhallowCharacter::ClientMonsterHitBlood_Implementation()
{
	PendingHitBlood = MonsterHitBlood;
}

void ADimhallowCharacter::StartKnockDown()
{
	if (!HasAuthority() || !KnockDownAnimation || !GetUpAnimation) return;
	KnockDownYaw = GetActorRotation().Yaw;
	++KnockDownCount;
	UE_LOG(LogDimhallow, Log, TEXT("[Knockdown][Server] %s knocked over by a teammate"), *GetName());
	OnRep_KnockDownCount();
}

void ADimhallowCharacter::OnRep_KnockDownCount()
{
	KnockDownStart = GetWorld()->GetTimeSeconds();
	bKnockDownGetUpDone = false;
	if (GetNetMode() != NM_DedicatedServer && KnockDownSound)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(KnockDownSoundRadius);
		UGameplayStatics::PlaySoundAtLocation(this, KnockDownSound, GetActorLocation(), FRotator::ZeroRotator, 1.f, FMath::FRandRange(0.94f, 1.06f), 0.f, Attenuation);
	}
}

float ADimhallowCharacter::GetKnockDownFallLength() const
{
	return KnockDownAnimation ? FMath::Min(KnockDownEndTime, KnockDownAnimation->GetPlayLength()) : 0.0f;
}

float ADimhallowCharacter::GetKnockDownTotalLength() const
{
	const float GetUp = GetUpAnimation ? FMath::Max(FMath::Min(GetUpEndTime, GetUpAnimation->GetPlayLength()) - GetUpStartTime, 0.0f) : 0.0f;
	return GetKnockDownFallLength() + GetUp;
}

float ADimhallowCharacter::GetKnockDownElapsed() const
{
	if (KnockDownStart < 0.0 || !GetWorld()) return -1.0f;
	return static_cast<float>(GetWorld()->GetTimeSeconds() - KnockDownStart);
}

bool ADimhallowCharacter::IsKnockedDown() const
{
	const float Elapsed = GetKnockDownElapsed();
	return Elapsed >= 0.0f && Elapsed < GetKnockDownTotalLength() && !bDowned && !bDead && !bEscaped && !Executor;
}

USkeletalMeshComponent* ADimhallowCharacter::MakeKnockDownPoseMesh(const TCHAR* Name)
{
	USkeletalMeshComponent* Pose = NewObject<USkeletalMeshComponent>(this, Name);
	// 몸의 자식이면 몸보다 늦게 계산돼 서로 기다리게 되므로 캡슐에 붙입니다. 자세만 읽고 위치는 쓰지 않습니다
	Pose->SetupAttachment(GetCapsuleComponent());
	Pose->SetSkeletalMeshAsset(GetMesh()->GetSkeletalMeshAsset());
	Pose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pose->SetHiddenInGame(true);
	Pose->SetCastShadow(false);
	Pose->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Pose->RegisterComponent();
	GetMesh()->AddTickPrerequisiteComponent(Pose);
	if (FirstPersonMesh) FirstPersonMesh->AddTickPrerequisiteComponent(Pose);
	return Pose;
}

void ADimhallowCharacter::UpdateKnockDown(float DeltaSeconds)
{
	KnockDownAlpha = 0.0f;
	KnockDownGetUpAlpha = 0.0f;
	const float Elapsed = GetKnockDownElapsed();
	const float Total = GetKnockDownTotalLength();
	const bool bActive = Elapsed >= 0.0f && Elapsed < Total + KnockDownBlendOutTime && !bDowned && !bDead && !bEscaped && !Executor
		&& GetNetMode() != NM_DedicatedServer && KnockDownAnimation && GetUpAnimation && GetMesh() && GetMesh()->GetSkeletalMeshAsset();
	const float Fall = GetKnockDownFallLength();

	// 일어나기 시작할 때 일어나는 쪽으로 몸이 돌아서므로, 내 시점도 그 방향으로 돌려 둡니다. 일어난 뒤 그 방향을 보고 섭니다
	if (bActive && Elapsed >= Fall && !bKnockDownGetUpDone)
	{
		bKnockDownGetUpDone = true;
		if (IsLocallyControlled() && Controller)
		{
			FRotator View = Controller->GetControlRotation();
			View.Yaw = KnockDownYaw + 180.0f;
			View.Pitch = 0.0f;
			Controller->SetControlRotation(View);
		}
		if (GetUpSound)
		{
			USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
			Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(KnockDownSoundRadius);
			UGameplayStatics::PlaySoundAtLocation(this, GetUpSound, GetActorLocation(), FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
		}
	}
	// 서버의 내 캐릭터도 돌려야 하므로 서버에서 직접 조종하는 경우는 위에서 같이 처리됩니다

	// 쓰러지는 동안 1인칭 팔과 든 물건은 숨깁니다. 화면이 머리를 따라 바닥까지 내려가면 팔이 허공에 떠 보입니다
	const bool bHideArms = bActive && Elapsed < Total;
	if (bHideArms != bKnockDownHidArms && FirstPersonMesh)
	{
		bKnockDownHidArms = bHideArms;
		// 숨기기 직전에 보이던 것만 기억해 두었다가 그것만 다시 켭니다. 한꺼번에 켜면 원래 꺼져 있던 부품까지 켜져
		// 손에 든 물건 옆에 같은 물건이 하나 더 떠 보입니다
		if (bHideArms)
		{
			TArray<USceneComponent*> Parts; FirstPersonMesh->GetChildrenComponents(true, Parts); Parts.Add(FirstPersonMesh);
			KnockDownHiddenParts.Reset();
			for (USceneComponent* Part : Parts) if (Part && Part->GetVisibleFlag()) { KnockDownHiddenParts.Add(Part); Part->SetVisibility(false); }
		}
		else
		{
			for (const TWeakObjectPtr<USceneComponent>& Part : KnockDownHiddenParts) if (Part.IsValid()) Part->SetVisibility(true);
			KnockDownHiddenParts.Reset();
		}
		// 3인칭 몸이 손에 든 물건도 쓰러져 있는 동안은 숨깁니다. 들고 있던 것은 그대로이고 일어나면 다시 보입니다.
		// 다른 곳에서 켜고 끄는 보이기 설정과 겹치지 않게 게임 안 숨김으로 따로 처리합니다
		if (ThirdPersonHeldMesh) ThirdPersonHeldMesh->SetHiddenInGame(bHideArms, true);
	}
	if (!bActive) return;

	if (!KnockDownPoseMesh) KnockDownPoseMesh = MakeKnockDownPoseMesh(TEXT("KnockDownPoseMesh"));
	if (!GetUpPoseMesh) GetUpPoseMesh = MakeKnockDownPoseMesh(TEXT("GetUpPoseMesh"));
	auto Hold = [](USkeletalMeshComponent* Pose, UAnimSequenceBase* Anim, float Time)
	{
		UAnimSingleNodeInstance* Single = Pose->GetSingleNodeInstance();
		if (!Single || Single->GetAnimationAsset() != Anim)
		{
			Pose->PlayAnimation(Anim, false);
			Single = Pose->GetSingleNodeInstance();
		}
		// 시간은 여기서 정하므로 스스로 흐르지 않게 멈춰 두고 자리만 옮깁니다
		if (Single)
		{
			Single->SetPlaying(false);
			Single->SetPosition(Time, false);
		}
	};
	Hold(KnockDownPoseMesh, KnockDownAnimation, FMath::Min(Elapsed, Fall));
	const float UpEnd = FMath::Min(GetUpEndTime, GetUpAnimation->GetPlayLength());
	Hold(GetUpPoseMesh, GetUpAnimation, FMath::Clamp(GetUpStartTime + (Elapsed - Fall), GetUpStartTime, UpEnd));

	const float In = KnockDownBlendInTime > 0.0f ? FMath::Clamp(Elapsed / KnockDownBlendInTime, 0.0f, 1.0f) : 1.0f;
	const float Out = KnockDownBlendOutTime > 0.0f ? FMath::Clamp((Total + KnockDownBlendOutTime - Elapsed) / KnockDownBlendOutTime, 0.0f, 1.0f) : (Elapsed < Total ? 1.0f : 0.0f);
	KnockDownAlpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(In, Out));
	KnockDownGetUpAlpha = KnockDownCrossFadeTime > 0.0f
		? FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Elapsed - (Fall - KnockDownCrossFadeTime * 0.5f)) / KnockDownCrossFadeTime, 0.0f, 1.0f))
		: (Elapsed >= Fall ? 1.0f : 0.0f);
}

bool ADimhallowCharacter::GetKnockDownBoneWorld(FName Bone, FTransform& Out) const
{
	if (KnockDownAlpha <= 0.0f || !KnockDownPoseMesh || !GetUpPoseMesh || !GetMesh() || !GetMesh()->GetSkeletalMeshAsset()) return false;
	const int32 Index = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Bone);
	const int32 Pelvis = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(TEXT("pelvis"));
	const TArray<FTransform>& Fall = KnockDownPoseMesh->GetComponentSpaceTransforms();
	const TArray<FTransform>& Up = GetUpPoseMesh->GetComponentSpaceTransforms();
	if (!Fall.IsValidIndex(Index) || !Up.IsValidIndex(Index) || !Fall.IsValidIndex(Pelvis) || !Up.IsValidIndex(Pelvis)) return false;
	// 모션은 골반이 옆으로 1m 넘게 밀려나므로, 골반이 늘 캡슐 위에 있게 수평으로 되돌립니다.
	// 그리고 액터가 아니라 쓰러질 때 본 방향을 기준으로 놓아, 시점이 돌아가도(일어날 때) 몸은 그대로 있습니다
	const FVector Feet = GetMesh()->GetComponentLocation();
	auto Place = [&](const TArray<FTransform>& Pose, float Yaw)
	{
		const FVector Drift(Pose[Pelvis].GetLocation().X, Pose[Pelvis].GetLocation().Y, 0.0f);
		return Pose[Index] * FTransform(-Drift) * FTransform(FRotator(0.0f, Yaw - 90.0f, 0.0f), Feet);
	};
	const FTransform A = Place(Fall, KnockDownYaw);
	const FTransform B = Place(Up, KnockDownYaw + 180.0f);
	Out.SetRotation(FQuat::Slerp(A.GetRotation(), B.GetRotation(), KnockDownGetUpAlpha).GetNormalized());
	Out.SetLocation(FMath::Lerp(A.GetLocation(), B.GetLocation(), KnockDownGetUpAlpha));
	Out.SetScale3D(FVector::OneVector);
	return true;
}

void ADimhallowCharacter::ApplyKnockDownPose(USkeletalMeshComponent* PoseMesh)
{
	if (KnockDownAlpha <= 0.0f || !KnockDownPoseMesh || !GetUpPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset()) return;
	const TArray<FTransform>& Fall = KnockDownPoseMesh->GetComponentSpaceTransforms();
	const TArray<FTransform>& Up = GetUpPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Fall.Num() != Pose.Num() || Up.Num() != Pose.Num() || Pose.Num() == 0) return;
	const int32 Pelvis = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(TEXT("pelvis"));
	if (!Pose.IsValidIndex(Pelvis)) return;
	// 온몸을 덮습니다. 위치는 GetKnockDownBoneWorld와 같은 기준으로 놓고 이 메시 기준으로 되돌립니다
	const FTransform ToMesh = PoseMesh->GetComponentTransform().Inverse();
	const FVector Feet = GetMesh()->GetComponentLocation();
	const FTransform FallFrame = FTransform(-FVector(Fall[Pelvis].GetLocation().X, Fall[Pelvis].GetLocation().Y, 0.0f)) * FTransform(FRotator(0.0f, KnockDownYaw - 90.0f, 0.0f), Feet) * ToMesh;
	const FTransform UpFrame = FTransform(-FVector(Up[Pelvis].GetLocation().X, Up[Pelvis].GetLocation().Y, 0.0f)) * FTransform(FRotator(0.0f, KnockDownYaw + 90.0f, 0.0f), Feet) * ToMesh;
	for (int32 Bone = 1; Bone < Pose.Num(); ++Bone)
	{
		const FTransform A = Fall[Bone] * FallFrame;
		const FTransform B = Up[Bone] * UpFrame;
		const FQuat Rot = FQuat::Slerp(A.GetRotation(), B.GetRotation(), KnockDownGetUpAlpha).GetNormalized();
		const FVector Loc = FMath::Lerp(A.GetLocation(), B.GetLocation(), KnockDownGetUpAlpha);
		Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Rot, KnockDownAlpha).GetNormalized());
		Pose[Bone].SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Loc, KnockDownAlpha));
	}
}

void ADimhallowCharacter::ServerPunch_Implementation()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!PunchAnimation || Now - LastPunchServerTime < PunchInterval || !CanPlay() || IsKnockedDown() || RepairGenerator || Executor || IsGrabbing()) return;
	if (Inventory && Inventory->GetEquippedItem()) return;
	LastPunchServerTime = Now;
	++PunchCount;
	OnRep_PunchCount();
	UE_LOG(LogDimhallow, Log, TEXT("[Punch][Server] %s punches"), *GetName());
	GetWorldTimerManager().SetTimer(PunchTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { LandPunch(); }), FMath::Max(GetPunchHitDelay(), KINDA_SMALL_NUMBER), false);
}

void ADimhallowCharacter::OnRep_PunchCount()
{
	PunchStart = GetWorld()->GetTimeSeconds();
	if (GetNetMode() == NM_DedicatedServer || !PunchSwingSound) return;
	// 휙 소리는 맞든 빗나가든 주먹을 내지르기 시작할 때 냅니다. 모션에서 주먹이 다 뻗는 순간(맞는 소리)보다 조금 앞입니다
	const float Lead = FMath::Max(GetPunchHitDelay() - PunchFirstPersonOutTime - 0.05f, KINDA_SMALL_NUMBER);
	FTimerHandle Swing;
	GetWorldTimerManager().SetTimer(Swing, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(KnockDownSoundRadius * 0.6f);
		UGameplayStatics::PlaySoundAtLocation(this, PunchSwingSound, GetActorLocation(), FRotator::ZeroRotator, 0.6f, FMath::FRandRange(0.95f, 1.08f), 0.f, Attenuation);
	}), Lead, false);
}

void ADimhallowCharacter::LandPunch()
{
	// 뻗는 사이에 쓰러졌거나 물건을 꺼냈으면 헛방입니다
	if (!HasAuthority() || !CanPlay() || IsKnockedDown() || (Inventory && Inventory->GetEquippedItem())) return;
	const FVector Start = GetPawnViewLocation();
	const FVector Direction = GetBaseAimRotation().Vector();
	const FVector End = Start + Direction * PunchReach;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PunchBlow), false, this);
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	Query.AddIgnoredActors(Attached);
	TArray<FHitResult> PawnHits;
	GetWorld()->SweepMultiByObjectType(PawnHits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(PunchHitRadius), Query);
	FHitResult Wall;
	const bool bWall = GetWorld()->SweepSingleByChannel(Wall, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(PunchHitRadius * 0.3f), Query);
	for (const FHitResult& Hit : PawnHits)
	{
		ADimhallowCharacter* Mate = Cast<ADimhallowCharacter>(Hit.GetActor());
		if (bWall && Wall.Distance + 1.0f < Hit.Distance && Wall.GetActor() != Hit.GetActor()) break;
		// 괴물은 주먹에 꿈쩍도 하지 않습니다(제단 괴물처럼 작고 약한 것만 맞습니다). 막지 않고 지나쳐 뒤의 동료를 찾지도 않습니다
		if (AMonsterBase* Monster = Cast<AMonsterBase>(Hit.GetActor()))
		{
			if (Monster->IsDead()) continue;
			if (!Monster->IsHurtByPunch()) break;
			UGameplayStatics::ApplyPointDamage(Monster, PunchDamage, Direction, Hit, GetController(), this, UDamageType::StaticClass());
			MulticastPunchHit(Hit.ImpactPoint);
			UE_LOG(LogDimhallow, Log, TEXT("[Punch][Server] %s punched %s: %.0f damage"), *GetName(), *Monster->GetName(), PunchDamage);
			return;
		}
		if (!Mate || Mate == this || !Mate->CanPlay()) continue;
		UGameplayStatics::ApplyPointDamage(Mate, PunchDamage, Direction, Hit, GetController(), this, UDamageType::StaticClass());
		// 맞은 쪽으로 살짝 밀려나며 쓰러집니다. 누워 있을 때 맞아도 밀립니다(쓰러지는 모션만 다시 나오지 않음). 이 주먹에 기절했으면 밀지 않습니다
		if (!Mate->IsDowned() && !Mate->IsDead())
		{
			const FVector Push = FVector(Direction.X, Direction.Y, 0.0f).GetSafeNormal() * PunchKnockback;
			Mate->LaunchCharacter(Push + FVector(0.0f, 0.0f, PunchKnockbackLift), true, false);
		}
		// 정신을 차리게 하는 건 겁에 질린 사람(공포심이 높을 때)에게만 통합니다
		if (UFearComponent* MateFear = Mate->GetFear(); MateFear && MateFear->GetFear() >= PunchFearReliefMinFear)
			MateFear->ChangeFear(-PunchFearRelief, TEXT("punched by a teammate"));
		MulticastPunchHit(Hit.ImpactPoint);
		Mate->ClientPunched(Direction);
		UE_LOG(LogDimhallow, Log, TEXT("[Punch][Server] %s punched %s: %.0f damage"), *GetName(), *Mate->GetName(), PunchDamage);
		return;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Punch][Server] %s punched at nothing"), *GetName());
}

void ADimhallowCharacter::MulticastPunchHit_Implementation(FVector_NetQuantize Where)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 때린 사람의 모션이 모두의 화면에서 잠깐 멈칫하고, 때린 사람 화면은 살짝 튕깁니다
	PunchHitStopStart = GetWorld()->GetTimeSeconds();
	if (!PunchHitSound) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(KnockDownSoundRadius);
	UGameplayStatics::PlaySoundAtLocation(this, PunchHitSound, Where, FRotator::ZeroRotator, 0.6f, FMath::FRandRange(0.95f, 1.05f), 0.f, Attenuation);
}

void ADimhallowCharacter::UpdatePunch(float DeltaSeconds)
{
	PunchAlpha = 0.0f;
	if (GetNetMode() == NM_DedicatedServer || (PunchStart < 0.0 && PunchTestElapsed < 0.0f) || !PunchAnimation || !GetMesh() || !GetMesh()->GetSkeletalMeshAsset()) return;
	const float Rate = FMath::Max(PunchPlayRate, 0.1f);
	// 맞는 순간 잠깐 멈칫합니다(히트스톱). 멈춘 시간만큼 모션 시간을 빼서 그 자세에 머물렀다가 이어집니다
	const double Now = GetWorld()->GetTimeSeconds();
	const float Stopped = PunchHitStopStart >= PunchStart ? static_cast<float>(FMath::Clamp(Now - PunchHitStopStart, 0.0, static_cast<double>(PunchHitStopTime))) : 0.0f;
	const float Elapsed = PunchTestElapsed >= 0.0f ? PunchTestElapsed : static_cast<float>(Now - PunchStart) - Stopped;
	const float Length = FMath::Max(FMath::Min(PunchEndTime, PunchAnimation->GetPlayLength()) - PunchStartTime, 0.01f) / Rate;
	if (Elapsed >= Length || IsKnockedDown() || bDowned || bDead || bEscaped || Executor) return;
	if (!PunchPoseMesh) PunchPoseMesh = MakeKnockDownPoseMesh(TEXT("PunchPoseMesh"));
	UAnimSingleNodeInstance* Single = PunchPoseMesh->GetSingleNodeInstance();
	if (!Single || Single->GetAnimationAsset() != PunchAnimation)
	{
		PunchPoseMesh->PlayAnimation(PunchAnimation, false);
		Single = PunchPoseMesh->GetSingleNodeInstance();
	}
	if (Single)
	{
		Single->SetPlaying(false);
		Single->SetPosition(PunchStartTime + Elapsed * Rate, false);
	}
	PunchClipTime = PunchStartTime + Elapsed * Rate;
	// 1인칭 주먹은 모션에서 주먹이 다 뻗는 순간(맞는 판정·소리)에 딱 다 뻗도록 그만큼 늦게 내지릅니다
	PunchFirstPersonElapsed = Elapsed - (GetPunchHitDelay() - PunchFirstPersonOutTime);

	const float In = PunchBlendInTime > 0.0f ? FMath::Clamp(Elapsed / PunchBlendInTime, 0.0f, 1.0f) : 1.0f;
	const float Out = PunchBlendOutTime > 0.0f ? FMath::Clamp((Length - Elapsed) / PunchBlendOutTime, 0.0f, 1.0f) : 1.0f;
	PunchAlpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(In, Out));
	// 서 있으면 다리까지 온몸으로, 걷고 있으면 다리는 걷던 대로 두고 상체만 칩니다. 둘 사이는 부드럽게 넘어갑니다
	const float Still = GetVelocity().Size2D() < PunchStillSpeed ? 1.0f : 0.0f;
	PunchLegAlpha = Elapsed < DeltaSeconds * 1.5f ? Still : FMath::FInterpConstantTo(PunchLegAlpha, Still, DeltaSeconds, 1.0f / PunchLegBlendTime);
}

void ADimhallowCharacter::ApplyPunchPose(USkeletalMeshComponent* PoseMesh, bool bFirstPerson)
{
	if (PunchAlpha <= 0.0f || !PunchPoseMesh || !PoseMesh || !PoseMesh->GetSkeletalMeshAsset() || !CanPlay()) return;
	const TArray<FTransform>& Source = PunchPoseMesh->GetComponentSpaceTransforms();
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(PoseMesh->GetComponentSpaceTransforms());
	if (Source.Num() != Pose.Num() || Source.Num() == 0) return;
	const FReferenceSkeleton& Skeleton = PoseMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Upper = Skeleton.FindBoneIndex(UseAnimationRootBone);
	const int32 Pelvis = Upper != INDEX_NONE ? Skeleton.GetParentIndex(Upper) : INDEX_NONE;
	if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Pelvis)) return;
	auto IsUnder = [&Skeleton](int32 Bone, int32 Top)
	{
		while (Bone != INDEX_NONE && Bone != Top) Bone = Skeleton.GetParentIndex(Bone);
		return Bone == Top && Top != INDEX_NONE;
	};
	auto Blend = [&Pose](int32 Bone, const FTransform& Wanted, float Alpha)
	{
		Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Wanted.GetRotation(), Alpha).GetNormalized());
		Pose[Bone].SetTranslation(FMath::Lerp(Pose[Bone].GetTranslation(), Wanted.GetTranslation(), Alpha));
	};
	if (bFirstPerson)
	{
		// 1인칭: 모션 대신 오른팔을 IK로 직접 움직입니다. 어깨 앞(당긴 주먹)에서 화면 가운데 앞으로 곧게 내질렀다가 돌아옵니다.
		// 손은 팔뚝 방향을 그대로 이어 손목이 꺾이지 않게 하고, 발전기 고칠 때 쥐는 주먹 모양을 씁니다
		const float T = PunchFirstPersonElapsed;
		const float Out = FMath::Clamp(T / PunchFirstPersonOutTime, 0.0f, 1.0f);
		const float Back = FMath::Clamp((T - PunchFirstPersonOutTime - PunchFirstPersonHoldTime) / PunchFirstPersonBackTime, 0.0f, 1.0f);
		const float Extend = FMath::InterpEaseOut(0.0f, 1.0f, Out, 2.0f) * (1.0f - FMath::InterpEaseInOut(0.0f, 1.0f, Back, 2.0f));
		const FQuat MeshToActor = PoseMesh->GetComponentQuat().Inverse() * GetActorQuat();
		const FQuat Look = MeshToActor * FRotator(FRotator::NormalizeAxis(GetBaseAimRotation().Pitch), 0.0f, 0.0f).Quaternion();
		PlayerBodyPose::FArmSettings Arm;
		Arm.EyeOffset = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetRelativeLocation() : FVector::ZeroVector;
		Arm.HandOffset = FMath::Lerp(PunchFirstPersonPullBack, PunchFirstPersonOffset, Extend);
		Arm.ElbowHint = RepairElbowHintRight;
		const FVector Reach = Arm.HandOffset - RepairShoulderOffset;
		const FRotator Along(FMath::RadiansToDegrees(FMath::Atan2(Reach.Z, Reach.Size2D())), FMath::RadiansToDegrees(FMath::Atan2(Reach.Y, Reach.X)), 0.0f);
		Arm.HandRotation = Along.Quaternion() * RepairHandRotationRight.Quaternion();
		Arm.FingerJointCurl = PunchFistFingerCurl;
		Arm.ThumbCurl = PunchFistThumbCurl;
		Arm.MaxStretch = 1.1f;
		// 1인칭 팔은 따로 아주 빨리 들어와(전체 블렌드 0.15초를 기다리면 내지르는 동작이 다 묻힙니다), 돌아오는 끝무렵에 빠집니다
		const float ArmAlpha = FMath::Clamp(T / 0.04f, 0.0f, 1.0f) * (1.0f - FMath::SmoothStep(0.5f, 1.0f, Back));
		PlayerBodyPose::ApplyArm(PoseMesh, Look, Arm, ArmAlpha);
		return;
	}
	// 다리와 골반: 서 있을 때만 모션을 따릅니다. 골반은 수평으로 몸 자리에 맞춰 둡니다
	const float Legs = PunchAlpha * PunchLegAlpha;
	if (Legs > 0.0f)
	{
		const FVector Shift(Pose[Pelvis].GetLocation().X - Source[Pelvis].GetLocation().X, Pose[Pelvis].GetLocation().Y - Source[Pelvis].GetLocation().Y, 0.0f);
		for (int32 Bone = 1; Bone < Pose.Num(); ++Bone)
		{
			if (Bone == Upper || IsUnder(Bone, Upper)) continue;
			FTransform Wanted = Source[Bone];
			Wanted.AddToTranslation(Shift);
			Blend(Bone, Wanted, Legs);
		}
	}
	// 상체는 모션 그대로의 방향(골반이 비트는 것까지)으로 지금 골반 자리에 얹습니다. 걸을 때 다리만 따로 걷습니다
	const FTransform ToBody(FQuat::Identity, Pose[Pelvis].GetLocation() - Source[Pelvis].GetLocation());
	for (int32 Bone = Upper; Bone < Pose.Num(); ++Bone)
	{
		if (IsUnder(Bone, Upper)) Blend(Bone, Source[Bone] * ToBody, PunchAlpha);
	}
}

void ADimhallowCharacter::ApplyGrabArm(USkeletalMeshComponent* PoseMesh, const FQuat& Look, float Alpha)
{
	// 오른팔을 IK로 눈앞 조금 아래로 뻗습니다. 손은 팔뚝 방향을 그대로 이어 손목이 꺾이지 않게 하고, 손가락은 살짝 오므려 쥔 모양입니다
	PlayerBodyPose::FArmSettings Arm;
	Arm.EyeOffset = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetRelativeLocation() : FVector::ZeroVector;
	Arm.HandOffset = GrabHandOffset;
	Arm.ElbowHint = RepairElbowHintRight;
	const FVector Reach = GrabHandOffset - RepairShoulderOffset;
	const FRotator Along(FMath::RadiansToDegrees(FMath::Atan2(Reach.Z, Reach.Size2D())), FMath::RadiansToDegrees(FMath::Atan2(Reach.Y, Reach.X)), 0.0f);
	Arm.HandRotation = Along.Quaternion() * RepairHandRotationRight.Quaternion();
	Arm.FingerCurl = GrabFingerCurl;
	Arm.ThumbCurl = GrabThumbCurl;
	Arm.MaxStretch = 1.1f;
	PlayerBodyPose::ApplyArm(PoseMesh, Look, Arm, FMath::SmoothStep(0.0f, 1.0f, Alpha));
}

float ADimhallowCharacter::GetPunchHitDelay() const
{
	return FMath::Max(PunchHitTime - PunchStartTime, 0.0f) / FMath::Max(PunchPlayRate, 0.1f);
}

void ADimhallowCharacter::ClientPunched_Implementation(FVector_NetQuantizeNormal Direction)
{
	PunchedStart = GetWorld()->GetTimeSeconds();
	// 주먹이 내 시선의 오른쪽으로 밀고 가면 고개가 오른쪽으로, 정면으로 오면 고개가 뒤로 젖혀집니다. 옆으로 거의 안 밀리면 좌우는 무작위로 조금 섞습니다
	const FRotator View = GetControlRotation();
	const float Side = FVector::DotProduct(Direction, FRotationMatrix(View).GetUnitAxis(EAxis::Y));
	const float Ahead = FVector::DotProduct(Direction, View.Vector());
	const float Yaw = FMath::Abs(Side) > 0.2f ? FMath::Sign(Side) : (FMath::RandBool() ? 0.5f : -0.5f);
	PunchedJerkDirection = FVector2D(Yaw, FMath::Max(-Ahead, 0.0f) * 0.7f);
	if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager && PunchedFlashAmount > 0.0f)
	{
		PC->PlayerCameraManager->StartCameraFade(PunchedFlashAmount, 0.0f, PunchedFlashTime, FLinearColor::White, false, false);
	}
}

bool ADimhallowCharacter::IsInLobbyLevel() const
{
	return UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName();
}
