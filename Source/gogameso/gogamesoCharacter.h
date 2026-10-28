// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Interaction/RepairSkillCheck.h"
#include "Interaction/Interactable.h"
#include "gogamesoCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class AInteractionTestActor;
class UStaticMeshComponent;
class AGeneratorActor;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AgogamesoCharacter : public ACharacter, public IInteractable
{
	GENERATED_BODY()
	friend class FDisconnectInventoryTest;
	friend class FGeneratorInteractionTest;
	friend class FGeneratorRepairTest;
	friend class FEscapeTest;
	friend class FPlayerLifeTest;
	friend class AExitGateActor;

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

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
	AgogamesoCharacter();
    // 팀원 연결 지점: 괴물의 서버 공격 판정이 성공했을 때 호출합니다. 클라이언트 요청 RPC가 아닙니다.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Player|Life") bool DownPlayer();
    UFUNCTION(BlueprintPure, Category="Player|Life") bool IsDowned() const { return bDowned; }
    UFUNCTION(BlueprintPure, Category="Player|Life") bool IsEliminated() const { return bEliminated; }
    UFUNCTION(BlueprintPure, Category="Player|Life") bool CanPlay() const;
    virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
    virtual FText GetInteractionText_Implementation() const override;
    bool ReviveBy(AgogamesoCharacter* Helper);
    UFUNCTION(BlueprintPure, Category="Player|Life") double GetBleedOutAt() const { return BleedOutAt; }

	UFUNCTION(BlueprintPure, Category="Escape") bool HasEscaped() const { return bEscaped; }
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

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventorySlotSelected(int32 SlotIndex) const;

protected:
	UPROPERTY(ReplicatedUsing=OnRep_Life) bool bDowned = false;
    UPROPERTY(ReplicatedUsing=OnRep_Life) bool bEliminated = false;
    UPROPERTY(Replicated) double BleedOutAt = 0;
    UPROPERTY(EditDefaultsOnly, Category="Player|Life", meta=(ClampMin="1")) float BleedOutSeconds = 30;
    UFUNCTION() void OnRep_Life();
    void TickLife();
    UPROPERTY(ReplicatedUsing=OnRep_Escaped) bool bEscaped = false;
	UFUNCTION() void OnRep_Escaped();
	void EscapeOnServer();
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

	// 빈 슬롯은 nullptr입니다. 제거될 월드 액터 대신 아이템 종류를 보관합니다.
	// 현재 테스트 아이템용이며 내구도 등 인스턴스 상태는 이후 저장 구조를 확장합니다.
	UPROPERTY(ReplicatedUsing = OnRep_InventorySlots)
	TArray<TSubclassOf<AInteractionTestActor>> InventorySlots;

	// 소유 클라이언트가 슬롯 변경을 수신하면 호출합니다. 지금은 로그로 확인합니다.
	UFUNCTION()
	void OnRep_InventorySlots();

	// 선택은 서버에서 확정하며 UI에 필요한 슬롯 번호는 소유자에게만 전달합니다.
	UPROPERTY(Replicated)
	int32 SelectedSlotIndex = 0;

	// 외부 플레이어는 인벤토리 전체 대신 현재 장착한 종류만 받습니다.
	UPROPERTY(ReplicatedUsing = OnRep_EquippedItemClass)
	TSubclassOf<AInteractionTestActor> EquippedItemClass;

	UFUNCTION()
	void OnRep_EquippedItemClass();

	UFUNCTION(Server, Reliable)
	void ServerSelectSlot(int32 SlotIndex);

	// 획득이나 슬롯 전환이 성공한 뒤 서버의 슬롯 데이터로 장착 상태를 계산합니다.
	void UpdateEquipmentFromInventory();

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

	UPROPERTY(Transient)
	TSubclassOf<AInteractionTestActor> DisplayedItemClass;

	UPROPERTY(Transient)
	TSubclassOf<AInteractionTestActor> ThirdPersonDisplayedItemClass;

	void SelectFirstSlot();
	void SelectSecondSlot();
	void SelectInventorySlot(int32 SlotIndex);
	void RefreshLocalHeldItem();
	void RefreshHeldMesh(UStaticMeshComponent* HeldMeshComponent, USkeletalMeshComponent* ParentMesh,
		FName Socket, const FTransform& Offset, TSubclassOf<AInteractionTestActor> ItemClass,
		TSubclassOf<AInteractionTestActor>& CachedClass, bool bFirstPerson);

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

	UFUNCTION(Server, Reliable)
	void ServerDropSelectedItem();

	bool TryDropInventorySlot(int32 SlotIndex, bool bAllowStacking);
	bool TryDropRemainingInventory();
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
