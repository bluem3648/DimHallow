#include "Multiplayer/PlayerOptions.h"
#include "Dimhallow.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Components/AudioComponent.h"
#include "Components/SynthComponent.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundBase.h"
#include "Monster/MonsterBase.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "UObject/Package.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Multiplayer/BrightnessCameraModifier.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Interfaces/VoiceCapture.h"
#include "Voice/SafeVoiceCapture.h"
#include "Net/VoiceConfig.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "VoiceEngineImpl.h"
#include "VoiceInterfaceImpl.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <mmsystem.h>
#include <dsound.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	/** Seconds between checks that the options are still applied */
	constexpr float CheckInterval = 0.5f;

	// 엔진은 마이크 캡처를 항상 시스템 기본 장치로 만들고, 다른 장치를 고르는 공개 함수가 없습니다.
	// 엔진 클래스의 protected 멤버를 파생 클래스 이름으로 가리켜 캡처 객체에 접근합니다. 인스턴스는 만들지 않습니다.
	struct FOnlineVoiceAccess : FOnlineVoiceImpl
	{
		static IVoiceEnginePtr& GetEngine(FOnlineVoiceImpl& Voice)
		{
			return Voice.*(&FOnlineVoiceAccess::VoiceEngine);
		}
	};

	struct FVoiceEngineAccess : FVoiceEngineImpl
	{
		static TSharedPtr<IVoiceCapture>& GetCapture(FVoiceEngineImpl& Engine)
		{
			TSharedPtr<IVoiceCapture>& (FVoiceEngineImpl::*Getter)() = &FVoiceEngineAccess::GetVoiceCapture;
			return (Engine.*Getter)();
		}
	};

	/** The voice chat's microphone capture, or null while voice chat hasn't started */
	TSharedPtr<IVoiceCapture> FindVoiceCapture(const UWorld* World)
	{
		IOnlineSubsystem* Online = Online::GetSubsystem(World);

		// only these subsystems use the engine's voice classes reached above
		if (!Online || (Online->GetSubsystemName() != STEAM_SUBSYSTEM && Online->GetSubsystemName() != NULL_SUBSYSTEM))
		{
			return nullptr;
		}

		IOnlineVoicePtr Voice = Online->GetVoiceInterface();
		IVoiceEnginePtr Engine = Voice.IsValid() ? FOnlineVoiceAccess::GetEngine(static_cast<FOnlineVoiceImpl&>(*Voice)) : nullptr;
		if (!Engine.IsValid()) return nullptr;

		// 말이 한꺼번에 많이 쌓이면 엔진 마이크가 튕기므로, 처음 찾았을 때 안전한 것으로 감싸 엔진에도 그것을 쓰게 합니다
		TSharedPtr<IVoiceCapture>& Capture = FVoiceEngineAccess::GetCapture(static_cast<FVoiceEngineImpl&>(*Engine));
		FSafeVoiceCapture::Wrap(Capture);
		return Capture;
	}

#if PLATFORM_WINDOWS
	/** Adds each recording device's name, the same names the engine's voice capture looks devices up by */
	BOOL CALLBACK AddMicrophone(LPGUID Guid, LPCWSTR Description, LPCWSTR Module, LPVOID Context)
	{
		// the first entry without an id is the "primary capture driver", which is the system default
		if (Guid)
		{
			static_cast<TArray<FString>*>(Context)->AddUnique(FString(Description));
		}
		return true;
	}
#endif
}

void UPlayerOptions::Save()
{
	SaveConfig();
	// 설정 파일은 보통 게임을 끌 때 기록되므로, 튕겨도 남도록 바로 씁니다.
	GConfig->Flush(false, GetClass()->GetConfigName());
}

float UPlayerOptions::GetPlayerVoiceVolume(const APlayerState* Player)
{
	if (!Player || !Player->GetUniqueId().IsValid())
	{
		return 1.0f;
	}

	const float* Volume = Get()->PlayerVoiceVolumes.Find(Player->GetUniqueId().ToString());
	return Volume ? FMath::Clamp(*Volume, MinPlayerVoiceVolume, MaxPlayerVoiceVolume) : 1.0f;
}

float UPlayerOptions::GetPlayerVoicePlaybackVolume(const APlayerState* Player)
{
	return GetPlayerVoiceVolume(Player) * VoicePlaybackBaseGain * FMath::Clamp(Get()->VoiceVolume, MinVoiceVolume, MaxVoiceVolume);
}

USoundClass* UPlayerOptions::GetVoiceSoundClass()
{
	// 게임 소리는 전부 엔진 기본 사운드 클래스로 나오고, 게임 볼륨은 그 클래스의 볼륨으로 줄입니다.
	// 목소리는 부모가 없는 따로 된 클래스로 옮겨서 게임 볼륨의 영향을 받지 않게 합니다.
	static USoundClass* VoiceClass = nullptr;

	if (!VoiceClass)
	{
		VoiceClass = NewObject<USoundClass>(GetTransientPackage(), TEXT("VoiceChatSoundClass"));
		VoiceClass->AddToRoot();
	}

	if (FAudioDeviceManager* Devices = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
	{
		// a class made at run time isn't known to the audio devices until it is handed to them
		Devices->RegisterSoundClass(VoiceClass);
	}
	return VoiceClass;
}

void UPlayerOptions::UseVoiceSoundClass(UAudioComponent* VoiceAudio)
{
	// the engine plays each voice from a synth component that owns this audio component
	USynthComponent* Synth = VoiceAudio ? Cast<USynthComponent>(VoiceAudio->GetOuter()) : nullptr;
	USoundClass* VoiceClass = GetVoiceSoundClass();

	if (!Synth || Synth->SoundClass == VoiceClass)
	{
		return;
	}

	// 엔진은 재생을 시작할 때만 사운드 클래스를 읽으므로, 처음 한 번은 바로 다시 시작합니다. 그다음부터는 처음부터 이 클래스로 나옵니다.
	Synth->SoundClass = VoiceClass;

	if (Synth->IsPlaying())
	{
		Synth->Stop();
		Synth->Start();
	}
}

namespace
{
	/** Class each sorted sound had before, given back when play ends */
	TMap<TWeakObjectPtr<USoundBase>, TWeakObjectPtr<USoundClass>> OriginalSoundClasses;

	/** Works out a sound's category from where it is, or returns false for a sound to leave alone */
	bool FindSoundCategory(const USoundBase* Sound, EGameSoundCategory& OutCategory)
	{
		// 음성 채팅은 따로 된 클래스가 있으므로 건드리지 않습니다.
		if (Sound->GetTypedOuter<USynthComponent>()) return false;

		// 실행 중에 만든 소리(탈출구 사이렌 등)는 주인으로 나눕니다.
		if (const AActor* Owner = Sound->GetTypedOuter<AActor>())
		{
			OutCategory = Owner->IsA<AMonsterBase>() ? EGameSoundCategory::Monster : EGameSoundCategory::Effects;
			return true;
		}

		// 에셋은 폴더로 나눕니다. 엔진 소리는 전체 볼륨만 따릅니다.
		const FString Path = Sound->GetPathName();
		if (!Path.StartsWith(TEXT("/Game/"))) return false;
		if (Path.Contains(TEXT("/Monster/"))) OutCategory = EGameSoundCategory::Monster;
		else if (Path.StartsWith(TEXT("/Game/Audio/Environment/")) || Path.StartsWith(TEXT("/Game/Audio/Music/Amb_"))) OutCategory = EGameSoundCategory::Ambient;
		else if (Path.StartsWith(TEXT("/Game/Audio/UI/")) || Path.StartsWith(TEXT("/Game/Audio/Music/"))) OutCategory = EGameSoundCategory::Menu;
		else OutCategory = EGameSoundCategory::Effects;
		return true;
	}
}

float& UPlayerOptions::GetCategoryVolume(EGameSoundCategory Category)
{
	switch (Category)
	{
	case EGameSoundCategory::Monster: return MonsterVolume;
	case EGameSoundCategory::Ambient: return AmbientVolume;
	case EGameSoundCategory::Menu: return MenuVolume;
	default: return EffectsVolume;
	}
}

USoundClass* UPlayerOptions::GetCategorySoundClass(EGameSoundCategory Category)
{
	// 목소리 클래스처럼 실행 중에 만들고 부모를 두지 않습니다. 에셋으로 만들면 다른 사람 작업과 합쳐지지 않기 때문입니다.
	static USoundClass* Classes[static_cast<int32>(EGameSoundCategory::Count)] = {};
	const int32 Index = FMath::Clamp(static_cast<int32>(Category), 0, static_cast<int32>(EGameSoundCategory::Count) - 1);
	if (!Classes[Index])
	{
		static const TCHAR* Names[] = { TEXT("MonsterSoundClass"), TEXT("EffectsSoundClass"), TEXT("AmbientSoundClass"), TEXT("MenuSoundClass") };
		Classes[Index] = NewObject<USoundClass>(GetTransientPackage(), Names[Index]);
		Classes[Index]->AddToRoot();
	}
	return Classes[Index];
}

void UPlayerOptions::SortSound(USoundBase* Sound)
{
	EGameSoundCategory Category;
	if (!IsValid(Sound) || !FindSoundCategory(Sound, Category)) return;
	USoundClass* Class = GetCategorySoundClass(Category);
	if (Sound->SoundClassObject == Class) return;
	if (!OriginalSoundClasses.Contains(Sound)) OriginalSoundClasses.Add(Sound, Sound->SoundClassObject.Get());
	Sound->SoundClassObject = Class;
}

void UPlayerOptions::SortLoadedSounds()
{
	// 목록을 도는 중에는 새 오브젝트(종류별 클래스)를 만들 수 없으므로, 먼저 모은 뒤에 옮깁니다.
	TArray<USoundBase*> Sounds;
	for (TObjectIterator<USoundBase> It; It; ++It)
	{
		if (!It->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) Sounds.Add(*It);
	}
	for (USoundBase* Sound : Sounds) SortSound(Sound);
}

void UPlayerOptions::RestoreSoundClasses()
{
	for (const TPair<TWeakObjectPtr<USoundBase>, TWeakObjectPtr<USoundClass>>& Pair : OriginalSoundClasses)
	{
		if (USoundBase* Sound = Pair.Key.Get()) Sound->SoundClassObject = Pair.Value.Get();
	}
	OriginalSoundClasses.Reset();
}

void UPlayerOptions::SetPlayerVoiceVolume(const APlayerState* Player, float Volume)
{
	// 플레이어는 온라인 id로 기억해서, 다음 방에서 같은 사람을 만나도 볼륨이 유지됩니다.
	if (Player && Player->GetUniqueId().IsValid())
	{
		Get()->PlayerVoiceVolumes.Add(Player->GetUniqueId().ToString(), FMath::Clamp(Volume, MinPlayerVoiceVolume, MaxPlayerVoiceVolume));
	}
}

void UPlayerOptionsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 에디터에서는 플레이를 다시 시작해도 엔진이 그대로라, 이미 밝기를 곱한 감마를 원래 값으로 잡으면 다시 곱해집니다.
	// 그래서 프로그램이 처음 켜졌을 때의 감마를 한 번만 기억해 둡니다.
	static const float OriginalDisplayGamma = GEngine ? GEngine->DisplayGamma : 2.2f;
	BaseDisplayGamma = OriginalDisplayGamma;

	// 패키징한 게임에서는 블루프린트 Print String과 엔진 경고 글자를 화면에 띄우지 않습니다. 에디터에서는 그대로 보입니다.
	if (!GIsEditor && GEngine)
	{
		GEngine->bEnableOnScreenDebugMessages = false;
		GEngine->bEnableOnScreenDebugMessagesDisplay = false;
	}

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick), CheckInterval);

	// 소리는 종류별 볼륨을 따로 두므로, 불러오는 즉시 종류별 사운드 클래스로 옮깁니다. 재생 시작 때 클래스를 읽기 때문입니다.
	// 클래스는 미리 만들어 둡니다. 불러오기 알림 중에 오브젝트를 새로 만들지 않게 하기 위해서입니다.
	for (int32 Index = 0; Index < static_cast<int32>(EGameSoundCategory::Count); ++Index)
	{
		UPlayerOptions::GetCategorySoundClass(static_cast<EGameSoundCategory>(Index));
	}
#if WITH_EDITOR
	// 패키징한 게임에는 이 알림이 없어서, 대신 Tick에서 새로 불러온 소리를 주기적으로 옮깁니다.
	PackagesLoadedHandle = FCoreUObjectDelegates::OnEndLoadPackage.AddUObject(this, &ThisClass::HandlePackagesLoaded);
#endif
	UPlayerOptions::SortLoadedSounds();
}

#if WITH_EDITOR
void UPlayerOptionsSubsystem::HandlePackagesLoaded(const FEndLoadPackageContext& Context)
{
	// 패키지 안을 도는 중에는 새 오브젝트를 만들 수 없으므로, 먼저 모은 뒤에 옮깁니다.
	TArray<USoundBase*> Sounds;
	for (UPackage* Package : Context.LoadedPackages)
	{
		if (!Package) continue;
		ForEachObjectWithPackage(Package, [&Sounds](UObject* Object)
		{
			if (USoundBase* Sound = Cast<USoundBase>(Object)) Sounds.Add(Sound);
			return true;
		});
	}
	for (USoundBase* Sound : Sounds) UPlayerOptions::SortSound(Sound);
}
#endif

void UPlayerOptionsSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
#if WITH_EDITOR
	FCoreUObjectDelegates::OnEndLoadPackage.Remove(PackagesLoadedHandle);
#endif
	UPlayerOptions::RestoreSoundClasses();

	// 플레이를 끝내면 에디터 화면은 원래 밝기로 돌려놓습니다.
	if (GEngine)
	{
		GEngine->DisplayGamma = BaseDisplayGamma;
	}

	// 에디터 소리도 원래 크기로 돌려놓습니다.
	if (USoundClass* GameClass = GetDefault<UAudioSettings>()->GetDefaultSoundClass())
	{
		GameClass->Properties.Volume = 1.0f;
	}
	for (int32 Index = 0; Index < static_cast<int32>(EGameSoundCategory::Count); ++Index)
	{
		UPlayerOptions::GetCategorySoundClass(static_cast<EGameSoundCategory>(Index))->Properties.Volume = 1.0f;
	}

	Super::Deinitialize();
}

TArray<FString> UPlayerOptionsSubsystem::GetMicrophoneDevices()
{
	TArray<FString> Devices;
#if PLATFORM_WINDOWS
	DirectSoundCaptureEnumerateW(&AddMicrophone, &Devices);
#endif
	return Devices;
}

float UPlayerOptionsSubsystem::GetMicrophoneLevel(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	TSharedPtr<IVoiceCapture> Capture = World ? FindVoiceCapture(World) : nullptr;

	if (!Capture.IsValid())
	{
		return -1.0f;
	}

	// with push-to-talk the microphone only records while the player talks, and is silent in between
	return Capture->IsCapturing() ? FMath::Max(Capture->GetCurrentAmplitude(), 0.0f) : 0.0f;
}

TSharedPtr<IVoiceCapture> UPlayerOptionsSubsystem::GetVoiceCapture(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? FindVoiceCapture(World) : nullptr;
}

bool UPlayerOptionsSubsystem::IsMicrophoneRecording(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	TSharedPtr<IVoiceCapture> Capture = World ? FindVoiceCapture(World) : nullptr;
	return Capture.IsValid() && Capture->IsCapturing();
}

void UPlayerOptionsSubsystem::ApplyNow()
{
	Tick(0.0f);
}

bool UPlayerOptionsSubsystem::Tick(float DeltaTime)
{
	if (!GetWorld())
	{
		return true;
	}

#if !WITH_EDITOR
	UPlayerOptions::SortLoadedSounds();
#endif
	ApplyVolume();

	// the engine reads the gain every time it records, so setting it is enough
	static IConsoleVariable* MicGain = IConsoleManager::Get().FindConsoleVariable(TEXT("voice.MicInputGain"));
	const float Gain = FMath::Clamp(UPlayerOptions::Get()->MicrophoneGain, UPlayerOptions::MinMicrophoneGain, UPlayerOptions::MaxMicrophoneGain) * UPlayerOptions::MicrophoneBaseGain;

	if (MicGain && MicGain->GetFloat() != Gain)
	{
		MicGain->Set(Gain, ECVF_SetByGameSetting);
	}

	// 엔진은 마이크 볼륨을 곱하기 전의 크기로 말소리인지 판단하고, 기본 기준(0.08)보다 작으면 아예 보내지 않습니다.
	// 그래서 설정의 마이크 테스트 막대가 움직여도 실제로는 아무것도 전송되지 않을 수 있었습니다.
	// 기준을 낮추고 마이크 볼륨으로 나눠서, 마이크 볼륨을 올리면 작은 소리도 전송되게 합니다.
	static IConsoleVariable* SilenceThreshold = IConsoleManager::Get().FindConsoleVariable(TEXT("voice.SilenceDetectionThreshold"));
	static IConsoleVariable* NoiseGateThreshold = IConsoleManager::Get().FindConsoleVariable(TEXT("voice.MicNoiseGateThreshold"));
	const float Threshold = UPlayerOptions::VoiceDetectionThreshold / FMath::Max(Gain, 0.05f);

	if (SilenceThreshold && SilenceThreshold->GetFloat() != Threshold)
	{
		SilenceThreshold->Set(Threshold, ECVF_SetByGameSetting);
	}

	if (NoiseGateThreshold && NoiseGateThreshold->GetFloat() != Threshold)
	{
		NoiseGateThreshold->Set(Threshold, ECVF_SetByGameSetting);
	}

	ApplyMicrophoneDevice();
	ApplySpeakerDevice();
	ApplyBrightness();
	ApplyFieldOfView();

	return true;
}

void UPlayerOptionsSubsystem::ApplyBrightness()
{
	// 밝기는 화면 감마가 아니라 카메라 노출로 바꿉니다(UBrightnessCameraModifier). 감마는 엔진 기본값 그대로 둡니다.
	if (GEngine && GEngine->DisplayGamma != BaseDisplayGamma)
	{
		GEngine->DisplayGamma = BaseDisplayGamma;
	}

	// the modifier reads the option every frame, so it only has to be on this computer's camera.
	// A camera manager is made again with each new player controller, on every map
	const APlayerController* Controller = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	APlayerCameraManager* CameraManager = Controller ? Controller->PlayerCameraManager.Get() : nullptr;

	if (CameraManager && !CameraManager->FindCameraModifierByClass(UBrightnessCameraModifier::StaticClass()))
	{
		CameraManager->AddNewCameraModifier(UBrightnessCameraModifier::StaticClass());
	}
}

void UPlayerOptionsSubsystem::ApplyFieldOfView()
{
	// 카메라는 이 컴퓨터의 플레이어 캐릭터에만 적용합니다. 다른 플레이어에게는 영향이 없습니다.
	const APlayerController* Controller = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	const float FieldOfView = FMath::Clamp(UPlayerOptions::Get()->FieldOfView, UPlayerOptions::MinFieldOfView, UPlayerOptions::MaxFieldOfView);

	if (Camera && Camera->FieldOfView != FieldOfView)
	{
		Camera->SetFieldOfView(FieldOfView);
	}
}

void UPlayerOptionsSubsystem::SetGameSoundCut(bool bCut)
{
	if (bGameSoundCut == bCut) return;
	bGameSoundCut = bCut;
	ApplyVolume();
}

void UPlayerOptionsSubsystem::ApplyVolume()
{
	UWorld* World = GetWorld();
	const float Volume = bGameSoundCut ? 0.0f : FMath::Clamp(UPlayerOptions::Get()->MasterVolume, UPlayerOptions::MinVolume, UPlayerOptions::MaxVolume);

	// 게임 볼륨은 장치 전체 볼륨이 아니라 게임 소리의 사운드 클래스 볼륨으로 줄입니다.
	// 장치 전체 볼륨은 로딩 화면과 화면 페이드(맵 이동, 괴물에게 잡혀 기절할 때)가 직접 1로 되돌려서, 설정한 볼륨이 풀렸습니다.
	// 사운드 클래스 볼륨은 엔진이 매 프레임 이 값을 읽으므로 맵이 바뀌어도 그대로입니다.
	if (USoundClass* GameClass = GetDefault<UAudioSettings>()->GetDefaultSoundClass())
	{
		if (GameClass->Properties.Volume != Volume)
		{
			GameClass->Properties.Volume = Volume;
		}
	}

	// 종류별 클래스는 부모가 없으므로 전체 볼륨을 직접 곱합니다. 실행 중에 만든 소리(사이렌 등)도 여기서 옮깁니다.
	UPlayerOptions* Options = UPlayerOptions::Get();
	for (int32 Index = 0; Index < static_cast<int32>(EGameSoundCategory::Count); ++Index)
	{
		const EGameSoundCategory Category = static_cast<EGameSoundCategory>(Index);
		const float CategoryVolume = Volume * FMath::Clamp(Options->GetCategoryVolume(Category), UPlayerOptions::MinVolume, UPlayerOptions::MaxVolume);
		USoundClass* Class = UPlayerOptions::GetCategorySoundClass(Category);
		if (Class->Properties.Volume != CategoryVolume) Class->Properties.Volume = CategoryVolume;
		// a class made at run time isn't known to the audio devices until it is handed to them, and a speaker switch makes new devices
		if (FAudioDeviceManager* Devices = GEngine ? GEngine->GetAudioDeviceManager() : nullptr) Devices->RegisterSoundClass(Class);
	}
	UPlayerOptions::SortLoadedSounds();

	// 판이 끝날 때 소리까지 줄이는 화면 페이드는 장치 전체 볼륨을 0으로 내리고, 맵을 옮겨도 되돌리지 않습니다.
	// 그래서 새 맵(로비)에 들어올 때마다 1로 되돌립니다. 같은 맵 안에서는 건드리지 않아 페이드가 그대로 이어집니다.
	if (World != AppliedVolumeWorld.Get())
	{
		if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(1.0f);
			AppliedVolumeWorld = World;
		}
	}
}

void UPlayerOptionsSubsystem::ApplyMicrophoneDevice()
{
	TSharedPtr<IVoiceCapture> Capture = FindVoiceCapture(GetWorld());

	// the capture is made when voice chat starts, and again after the engine resets it
	if (!Capture.IsValid())
	{
		return;
	}

	const FString& Device = UPlayerOptions::Get()->MicrophoneDevice;

	if (Capture == AppliedCapture.Pin() && Device == AppliedMicrophoneDevice)
	{
		return;
	}

	AppliedCapture = Capture;
	AppliedMicrophoneDevice = Device;

	// changing the device stops the recording, so it is restarted if it was running
	const bool bWasCapturing = Capture->IsCapturing();
	const int32 SampleRate = UVOIPStatics::GetVoiceSampleRate();
	const int32 NumChannels = UVOIPStatics::GetVoiceNumChannels();

	bool bChanged = Capture->ChangeDevice(Device, SampleRate, NumChannels);

	if (!bChanged && !Device.IsEmpty())
	{
		// the chosen microphone may have been unplugged
		UE_LOG(LogDimhallow, Warning, TEXT("[Options] Microphone '%s' is not available, using the system default"), *Device);
		bChanged = Capture->ChangeDevice(FString(), SampleRate, NumChannels);
	}

	if (bChanged && bWasCapturing)
	{
		Capture->Start();
	}

	UE_LOG(LogDimhallow, Log, TEXT("[Options] Microphone set to %s"), Device.IsEmpty() ? TEXT("system default") : *Device);
}

void UPlayerOptionsSubsystem::ApplySpeakerDevice()
{
	const FString& DeviceId = UPlayerOptions::Get()->SpeakerDeviceId;

	// the sound already starts on the system default, so there is nothing to switch until a device is picked
	if (AppliedSpeakerDeviceId.IsSet() ? AppliedSpeakerDeviceId.GetValue() == DeviceId : DeviceId.IsEmpty())
	{
		return;
	}

	AppliedSpeakerDeviceId = DeviceId;

	FOnCompletedDeviceSwap OnSwapped;
	OnSwapped.BindDynamic(this, &ThisClass::HandleSpeakerSwapped);
	UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(GetWorld(), DeviceId, OnSwapped);
}

void UPlayerOptionsSubsystem::HandleSpeakerSwapped(const FSwapAudioOutputResult& Result)
{
	if (Result.Result == ESwapAudioOutputDeviceResultState::Success)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Options] Speakers set to %s"), Result.RequestedDeviceId.IsEmpty() ? TEXT("system default") : *Result.RequestedDeviceId);
	}
	else
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Options] Could not switch speakers to %s"), *Result.RequestedDeviceId);
	}
}
