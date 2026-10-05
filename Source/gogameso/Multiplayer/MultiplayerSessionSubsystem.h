#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "MultiplayerSessionSubsystem.generated.h"

UCLASS()
class GOGAMESO_API UMultiplayerSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	UFUNCTION(BlueprintCallable, Category = "Multiplayer")
	void CheckOnlineService();
	UFUNCTION(BlueprintCallable, Category = "Multiplayer")
	void CreateRoom();
	UFUNCTION(BlueprintCallable, Category = "Multiplayer")
	void FindRooms();
	UFUNCTION(BlueprintCallable, Category = "Multiplayer")
	void JoinRoom(int32 RoomIndex);

private:
	IOnlineSessionPtr SessionInterface; // 방 생성, 검색, 참가 기능에 접근하는 객체
	FDelegateHandle CreateSessionDelegateHandle; // 등록한 콜백을 나중에 해제하기 위한 핸들
	TSharedPtr<class FOnlineSessionSearch> SessionSearch; // 방 검색 조건과 검색 결과 저장
	FDelegateHandle FindSessionsDelegateHandle; // 방 검색 콜백 등록
	void OnFindSessionsComplete(bool bWasSuccessful); // 검색이 끝나면 언리얼 온라인 서브시스템 호출
	void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	FDelegateHandle JoinSessionDelegateHandle; // 참가 완료 콜백 등록을 해제하기 위한 핸들
	void OnJoinSessionComplete( // 참가 결과는 성공 여부뿐 아니라 방 가득 참 등의 원인도 전달
	FName SessionName,
	EOnJoinSessionCompleteResult::Type Result);
};
