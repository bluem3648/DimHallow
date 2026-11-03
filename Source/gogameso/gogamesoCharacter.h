// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Interaction/RepairSkillCheck.h"
#include "gogamesoCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class AItemBase;
class UStaticMeshComponent;
class AGeneratorActor;
class UInventoryComponent;
class UTexture2D;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AgogamesoCharacter : public ACharacter
{
	GENERATED_BODY()
	friend class FDisconnectInventoryTest;
	friend class FGeneratorInteractionTest;
	friend class FItemUseTest;
	friend class FGeneratorRepairTest;
	friend class FEscapeTest;
	friend class FDownedTest;
	friend class FPlayerLifeTest;
	friend class FVendingMachineTest;
	friend class FSellMachineTest;
	friend class AExitGateActor;

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

	/** Optional item granted once by the server when this pawn begins play. */
	UPROPERTY(EditDefaultsOnly, Category="Inventory|Starting Equipment")
	TSubclassOf<AItemBase> StartingItemClass;

	/** Grants the configured item through the regular replicated inventory. */
	virtual void BeginPlay() override;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

public:
	AgogamesoCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION(BlueprintPure, Category="Escape") bool HasEscaped() const { return bEscaped; }
	UFUNCTION(BlueprintPure, Category="Downed") bool IsDowned() const { return bDowned; }
	/** Whether the right arm should hold the equipped item forward instead of swinging. */
	bool ShouldHoldItemForward() const;
	// 정상 플레이 제한 상태입니다. 기절 시 느린 이동만 별도로 허용합니다.
	bool IsOutOfPlay() const;
	bool CanPlay() const;
	/** Movement remains available while downed, but not after escape, disconnect or round end. */
	bool CanMoveInCurrentState() const;
	/** Speed cap used by server and autonomous movement prediction. */
	float GetDownedMoveSpeed() const { return DownedMoveSpeed; }
	/** Rejects jumping in movement simulation as well as at the input boundary. */
	virtual bool CanJumpInternal_Implementation() const override;
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Downed") bool DownPlayer();
	// 서버: 기절한 플레이어를 ReviveHealthFraction 체력으로 일으킵니다. 구급상자가 호출합니다.
	bool ReviveOnServer();
	// 탈출한 로컬 플레이어의 관전 대상입니다. 기절 시에는 자기 시점을 유지합니다.
	UFUNCTION(BlueprintPure, Category="Downed") AgogamesoCharacter* GetSpectateTarget() const { return SpectateTarget.Get(); }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION(BlueprintPure, Category="Generator") AGeneratorActor* GetRepairGenerator() const { return RepairGenerator; }
	UFUNCTION(BlueprintPure, Category="Generator") AGeneratorActor* GetDisplayGenerator() const;
	UFUNCTION(BlueprintPure, Category="Generator") FRepairSkillCheck GetSkillCheck() const { return SkillCheck; }
	UFUNCTION(BlueprintPure, Category="Generator") double GetRepairClock() const;
	void BeginRepairOnServer(AGeneratorActor* Generator);
	void ClearRepairOnServer();
	void StopRepairOnServer();
	void TickRepairOnServer();
	void CancelRepair();

	// 서버의 PawnLeavingGame에서 호출합니다. 실패한 슬롯은 숨긴 폰이 보관하며 재시도합니다.
	// true이면 전부 처리했거나 월드 종료 중이므로 컨트롤러가 폰을 제거해도 됩니다.
	bool DropInventoryOnDisconnect();

	// 매 프레임 로컬 플레이어가 바라보는 대상을 갱신합니다.
	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetInteractionPrompt() const;

	// 소유 플레이어의 위젯이 슬롯 문구를 읽습니다. 내부 슬롯 번호는 0부터 시작합니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	FText GetInventorySlotText(int32 SlotIndex) const;

	// 슬롯 칸 안에 작게 표시할 아이템 상태(이름, 탄약 등). 빈 슬롯은 빈 문구입니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	FText GetInventorySlotItemLabel(int32 SlotIndex) const;

	// 슬롯 칸에 표시할 아이템 이미지. 빈 슬롯이나 이미지가 없는 아이템은 null입니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	UTexture2D* GetInventorySlotIcon(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventorySlotSelected(int32 SlotIndex) const;

	UInventoryComponent* GetInventory() const { return Inventory; }

	virtual void PostInitializeComponents() override;

protected:
	UPROPERTY(ReplicatedUsing=OnRep_Escaped) bool bEscaped = false;
	UFUNCTION() void OnRep_Escaped();
	void EscapeOnServer();

	// 체력이 0이 되면 서버가 켭니다. 출혈 타이머 없이 구급상자로 살릴 때까지 유지됩니다.
	UPROPERTY(ReplicatedUsing=OnRep_Downed) bool bDowned = false;
	/** Slow movement while awaiting revival; animation may be added independently. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed|Movement", meta=(ClampMin="0", Units="cm/s"))
	float DownedMoveSpeed = 45.f;
	/** Initial vertical jump speed, applied to the movement component on spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement|Jump", meta=(ClampMin="1", Units="cm/s"))
	float JumpLaunchSpeed = 420.f;
	UFUNCTION() void OnRep_Downed();
	// 체력 컴포넌트의 OnDeath에 연결합니다. 서버에서만 상태를 바꿉니다.
	UFUNCTION() void HandleHealthDepleted();
	void DownOnServer();

	// 부활 시 회복하는 최대 체력 비율입니다. 0.5 = 절반.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0.01, ClampMax = 1))
	float ReviveHealthFraction = 0.5f;

	// 관전 대상을 바꿀 때 카메라가 넘어가는 시간입니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Downed", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float SpectateBlendTime = 0.3f;

	// 기절·부활 시 모든 컴퓨터에서 호출합니다. 쓰러지는 자세나 효과는 블루프린트에서 구현합니다.
	UFUNCTION(BlueprintImplementableEvent, Category="Downed") void OnDownedChanged(bool bNewDowned);

	// 로컬 전용입니다. 복제하지 않습니다.
	TWeakObjectPtr<AgogamesoCharacter> SpectateTarget;
	bool CanBeSpectated() const;
	// 관전 대상이 사라졌거나 쓰러졌으면 다음 동료로 바꾸고, 기절 상태가 아니면 내 시점으로 돌아옵니다.
	void RefreshSpectateView();
	void CycleSpectateTarget(int32 Step);

	UPROPERTY(Replicated) TObjectPtr<AGeneratorActor> RepairGenerator;
	UPROPERTY(Replicated) FRepairSkillCheck SkillCheck;
	double NextSkillCheckTime = 0;
	int32 LastSubmittedSkillId = INDEX_NONE;
	UFUNCTION(Server, Reliable) void ServerStopRepair();
	UFUNCTION(Server, Reliable) void ServerSubmitSkillCheck(int32 CheckId, double InputServerTime);
	void ResolveSkillCheck(int32 Result);
	// 언리얼 기본 거리 단위는 cm입니다. 250 = 2.5m.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction",
		meta = (ClampMin = "0.0"))
	float InteractionDistance = 250.0f;

	// 슬롯 데이터와 선택·버리기 요청은 인벤토리 컴포넌트가 서버 권한으로 처리합니다.
	// 캐릭터는 입력 연결과 손에 든 아이템 외형만 담당합니다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UInventoryComponent> Inventory;

	// 인벤토리가 바뀌면 손에 든 아이템 외형을 바로 맞춥니다.
	UFUNCTION()
	void HandleInventoryChanged();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> LocalHeldMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Equipment")
	TObjectPtr<UStaticMeshComponent> ThirdPersonHeldMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FName ThirdPersonHeldItemSocket = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FTransform ThirdPersonHeldItemOffset = FTransform::Identity;

	// 1인칭 팔의 오른손 본/소켓에 장착합니다. 없으면 카메라 오른쪽 아래에 표시합니다.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FName HeldItemSocket = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Equipment")
	FTransform HeldItemOffset = FTransform::Identity;

	/** Hand position while holding an item, from the eyes (camera) along the look direction: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldHandOffset = FVector(44.0f, 20.0f, -11.0f);

	/** Point the elbow bends toward while holding an item, from the eyes along the look direction */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldElbowHint = FVector(-6.0f, 45.0f, -67.0f);

	/** Hand rotation while holding an item, relative to the look direction. Zero points the hand bone's X axis where the player looks */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose")
	FRotator HeldHandRotation = FRotator(0.0f, 180.0f, 0.0f);

	/**
	 *  Where the held item sits relative to the hand while holding it, along the look direction: X forward, Y right, Z up.
	 *  The item always points where the player looks, whatever the hand rotation
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (Units = "cm"))
	FVector HeldItemGripOffset = FVector(12.0f, -5.0f, 0.0f);

	/** How far each finger joint bends toward the palm. Used by the left hand on two-handed items; the right hand takes the item's own setting */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float HeldFingerCurl = 35.0f;

	/** How far each thumb joint bends. Used by the left hand on two-handed items; the right hand takes the item's own setting */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float HeldThumbCurl = 15.0f;

	/** Right hand position while holding a two-handed item, from the eyes along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandRightOffset = FVector(22.0f, 15.0f, -12.0f);

	/** Left hand position supporting a two-handed item, from the eyes along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandLeftOffset = FVector(46.0f, 8.0f, -14.0f);

	/** Point the left elbow bends toward while supporting a two-handed item. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandLeftElbowHint = FVector(4.0f, -40.0f, -67.0f);

	/** Left hand rotation relative to the look direction. The default holds the palm up under the item, fingers forward */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands")
	FRotator TwoHandLeftRotation = FRotator(0.0f, 20.0f, -90.0f);

	/** Where a two-handed item sits relative to the right hand, along the look direction. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose|Two Hands", meta = (Units = "cm"))
	FVector TwoHandGripOffset = FVector(26.0f, -4.0f, 0.0f);

	/** Keeps the held item in the palm and pointing forward while the arm holds it, gripped where the item says. */
	void UpdateHeldItemGrip(UStaticMeshComponent* HeldMeshComponent, const FTransform& ItemOffset, TSubclassOf<AItemBase> ItemClass) const;

	/** Turn of the right hand around the palm that the item asks for, faded out while holding with both hands. */
	FQuat GetHeldHandTurn(TSubclassOf<AItemBase> ItemClass) const;

	/** How fast the arm moves into the hold pose and back, in full poses per second. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Equipment|Pose", meta = (ClampMin = 0.1, Units = "x"))
	float HoldPoseBlendSpeed = 5.0f;

	/** How far the hold pose is applied right now, 0 (arm swings freely) to 1 (holding forward). */
	float HoldPoseAlpha = 0.0f;
	/** How far the left hand supports a two-handed item right now, 0 to 1. */
	float TwoHandAlpha = 0.0f;
	/** Bone-finalized callbacks on the body and first-person meshes that apply the code poses. */
	FDelegateHandle BodyHoldPoseHandle, ArmsHoldPoseHandle;
	/**
	 *  Applies the held-item pose once the mesh's animation has finished for the frame.
	 *  Only the mesh this machine actually shows is posed: the first-person arms for the own player, the body for others
	 */
	void ApplyBodyPose(USkeletalMeshComponent* PoseMesh);
	/** Whether the equipped item is held with both hands. */
	bool IsHoldingTwoHanded() const;

	UPROPERTY(Transient)
	TSubclassOf<AItemBase> DisplayedItemClass;

	UPROPERTY(Transient)
	TSubclassOf<AItemBase> ThirdPersonDisplayedItemClass;

	void SelectFirstSlot();
	void SelectSecondSlot();
	void SelectNextSlot();
	void SelectPreviousSlot();
	void SelectInventorySlot(int32 SlotIndex);
	void RefreshLocalHeldItem();
	void RefreshHeldMesh(UStaticMeshComponent* HeldMeshComponent, USkeletalMeshComponent* ParentMesh,
		FName Socket, const FTransform& Offset, TSubclassOf<AItemBase> ItemClass,
		TSubclassOf<AItemBase>& CachedClass, bool bFirstPerson);

	// 대상을 강제로 유지하지 않는 약한 참조입니다.
	// 대상이 파괴되면 IsValid()로 확인할 수 있습니다.
	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> FocusedInteractable;

	// 카메라 앞을 검사하고 상호작용 대상을 갱신합니다.
	void UpdateInteractionTarget();

	// E키 입력 시 현재 대상을 다시 검사하고 서버에 상호작용을 요청합니다.
	void InteractInput();

	// Server: 이 함수의 본문은 서버에서 실행합니다.
	// Reliable: 연결이 유지되는 동안 재전송을 통해 전달을 보장합니다.
	//
	// 클라이언트는 자신이 소유한 캐릭터를 통해 서버에 요청합니다.
	UFUNCTION(Server, Reliable)
	void ServerRequestInteract(AActor* Target);
	bool ProcessInteractionRequest(AActor* Target);

	// G키는 선택된 슬롯만 버립니다. 위치와 아이템 종류는 서버가 결정합니다.
	void DropItemInput();

	// 좌클릭은 장착한 아이템 사용, R은 재장전입니다. 판정과 상태 변경은 아이템이 서버에서 처리합니다.
	bool CanUseItemInput() const;
	void UseItemPressed();
	void UseItemReleased();
	void ReloadItemInput();

	bool bDisconnectDropPending = false;
	float DisconnectDropRetrySeconds = 0.0f;

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;


public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

};
