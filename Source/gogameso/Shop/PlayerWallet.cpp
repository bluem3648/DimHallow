#include "Shop/PlayerWallet.h"
#include "gogameso.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Shop/ShopSettings.h"

#if WITH_DEV_AUTOMATION_TESTS
TWeakObjectPtr<UPlayerWallet> UWalletSubsystem::TestWallet;
#endif

FString UPlayerWallet::MakeSlotName(const FString& PlayerId)
{
	// 슬롯 이름은 파일 이름이 되므로 영문·숫자만 남깁니다.
	FString Safe;
	for (const TCHAR Char : PlayerId) Safe.AppendChar(FChar::IsAlnum(Char) ? Char : TEXT('_'));
	return TEXT("Money_") + (Safe.IsEmpty() ? FString(TEXT("Local")) : Safe);
}

void UPlayerWallet::Load(const FString& InPlayerId, int32 StartingMoney)
{
	PlayerId = InPlayerId;
	const FString Slot = MakeSlotName(PlayerId);
	const bool bExists = UGameplayStatics::DoesSaveGameExist(Slot, 0);
	const UMoneySaveGame* Saved = bExists ? ReadSave(Slot) : nullptr;

	// 세이브가 없거나, 읽을 수 없거나(깨짐·다른 형식), 값이 음수면 시작 금액으로 되돌립니다.
	PurchaseClasses.Reset();
	PurchaseCounts.Reset();
	if (Saved && Saved->Money >= 0)
	{
		// 구매 목록은 두 배열 길이가 맞을 때만 씁니다.
		if (Saved->PurchaseClasses.Num() == Saved->PurchaseCounts.Num())
		{
			PurchaseClasses = Saved->PurchaseClasses;
			PurchaseCounts = Saved->PurchaseCounts;
		}
		SetMoney(Saved->Money);
		UE_LOG(Loggogameso, Log, TEXT("[Money] Loaded %d from %s"), Money, *Slot);
		return;
	}
	if (bExists) UE_LOG(Loggogameso, Warning, TEXT("[Money] Save %s was broken or invalid. Reset to %d"), *Slot, StartingMoney);
	SetMoney(FMath::Max(0, StartingMoney));
	Save();
}

bool UPlayerWallet::TrySpend(int32 Amount)
{
	if (!CanAfford(Amount)) return false;
	SetMoney(Money - Amount);
	Save();
	return true;
}

void UPlayerWallet::Add(int32 Amount)
{
	if (Amount <= 0) return;
	// 아주 큰 금액이 더해져도 넘쳐서 음수가 되지 않게 합니다.
	SetMoney(static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Money) + Amount, MAX_int32)));
	Save();
}

namespace
{
	/** Marks a money save written by UPlayerWallet ("GGMS") */
	constexpr uint32 MoneySaveMagic = 0x534D4747;

	/** Bytes before the save game data: magic, data length, CRC of the data */
	constexpr int32 MoneySaveHeaderSize = sizeof(uint32) * 3;
}

void UPlayerWallet::SetSavedPurchases(const TArray<FString>& Classes, const TArray<int32>& Counts)
{
	if (Classes.Num() != Counts.Num() || (Classes == PurchaseClasses && Counts == PurchaseCounts)) return;
	PurchaseClasses = Classes;
	PurchaseCounts = Counts;
	Save();
	UE_LOG(Loggogameso, Log, TEXT("[Money] Saved %d kinds of bought items with the money"), PurchaseClasses.Num());
}

void UPlayerWallet::Save() const
{
	if (!WriteSave(MakeSlotName(PlayerId), Money, PurchaseClasses, PurchaseCounts))
		UE_LOG(Loggogameso, Error, TEXT("[Money] Could not save %s"), *MakeSlotName(PlayerId));
}

bool UPlayerWallet::WriteSave(const FString& Slot, int32 Amount, const TArray<FString>& Classes, const TArray<int32>& Counts)
{
	auto* Data = Cast<UMoneySaveGame>(UGameplayStatics::CreateSaveGameObject(UMoneySaveGame::StaticClass()));
	Data->Money = Amount;
	Data->PurchaseClasses = Classes;
	Data->PurchaseCounts = Counts;
	// 엔진은 깨진 세이브를 읽다가 멈출 수 있어서, 데이터 앞에 표식·길이·CRC를 붙여 읽기 전에 검사합니다.
	TArray<uint8> Payload;
	if (!UGameplayStatics::SaveGameToMemory(Data, Payload)) return false;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Magic = MoneySaveMagic;
	uint32 Length = Payload.Num();
	uint32 Crc = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	Writer << Magic << Length << Crc;
	Bytes.Append(Payload);
	return UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0);
}

UMoneySaveGame* UPlayerWallet::ReadSave(const FString& Slot)
{
	TArray<uint8> Bytes;
	if (!UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) || Bytes.Num() < MoneySaveHeaderSize) return nullptr;
	FMemoryReader Reader(Bytes);
	uint32 Magic = 0, Length = 0, Crc = 0;
	Reader << Magic << Length << Crc;
	if (Magic != MoneySaveMagic || Length != static_cast<uint32>(Bytes.Num() - MoneySaveHeaderSize)) return nullptr;
	const uint8* Payload = Bytes.GetData() + MoneySaveHeaderSize;
	if (FCrc::MemCrc32(Payload, Length) != Crc) return nullptr;
	const TArray<uint8> Data(Payload, Length);
	return Cast<UMoneySaveGame>(UGameplayStatics::LoadGameFromMemory(Data));
}

void UPlayerWallet::SetMoney(int32 NewMoney)
{
	Money = FMath::Max(0, NewMoney);
	OnMoneyChanged.Broadcast(Money);
}

void UWalletSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Wallet = NewObject<UPlayerWallet>(this);
}

UPlayerWallet* UWalletSubsystem::FindWallet(const UObject* WorldContext)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (TestWallet.IsValid()) return TestWallet.Get();
#endif
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UWalletSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UWalletSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetWallet() : nullptr;
}

UPlayerWallet* UWalletSubsystem::GetWallet()
{
	// Steam 로그인은 게임 시작 직후 끝나므로 계정이 바뀌었으면 그 계정의 돈을 다시 읽습니다.
	const FString PlayerId = GetLocalPlayerId();
	if (Wallet->GetPlayerId() != PlayerId) Wallet->Load(PlayerId, UShopSettings::Get()->StartingMoney);
	return Wallet;
}

FString UWalletSubsystem::GetLocalPlayerId() const
{
	const ULocalPlayer* Player = GetGameInstance()->GetFirstGamePlayer();
	const FUniqueNetIdRepl Id = Player ? Player->GetPreferredUniqueNetId() : FUniqueNetIdRepl();
	return Id.IsValid() ? Id->ToString() : FString(TEXT("Local"));
}
