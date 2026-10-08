// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "gogamesoCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class AInteractionTestActor;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AgogamesoCharacter : public ACharacter
{
	GENERATED_BODY()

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

	// 매 프레임 로컬 플레이어가 바라보는 대상을 갱신합니다.
	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetInteractionPrompt() const;

	// 소유 플레이어의 위젯이 슬롯 문구를 읽습니다. 내부 슬롯 번호는 0부터 시작합니다.
	UFUNCTION(BlueprintPure, Category = "Inventory")
	FText GetInventorySlotText(int32 SlotIndex) const;

protected:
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

	// 대상을 강제로 유지하지 않는 약한 참조입니다.
	// 대상이 파괴되면 IsValid()로 확인할 수 있습니다.
	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> FocusedInteractable;

	// 카메라 앞을 검사하고 상호작용 대상을 갱신합니다.
	void UpdateInteractionTarget();

	// E키 입력 시 현재 대상을 다시 검사하고 서버에 획득을 요청합니다.
	void InteractInput();

	// Server: 이 함수의 본문은 서버에서 실행합니다.
	// Reliable: 연결이 유지되는 동안 재전송을 통해 전달을 보장합니다.
	//
	// 클라이언트는 자신이 소유한 캐릭터를 통해 서버에 요청합니다.
	UFUNCTION(Server, Reliable)
	void ServerRequestPickup(AActor* Target);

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
