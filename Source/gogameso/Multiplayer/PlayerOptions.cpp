#include "Multiplayer/PlayerOptions.h"
#include "gogameso.h"
#include "AudioDevice.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Interfaces/VoiceCapture.h"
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
		static TSharedPtr<IVoiceCapture> GetCapture(FVoiceEngineImpl& Engine)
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
		return Engine.IsValid() ? FVoiceEngineAccess::GetCapture(static_cast<FVoiceEngineImpl&>(*Engine)) : nullptr;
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
}

void UPlayerOptionsSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);

	// 플레이를 끝내면 에디터 화면은 원래 밝기로 돌려놓습니다.
	if (GEngine)
	{
		GEngine->DisplayGamma = BaseDisplayGamma;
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

	ApplyVolume();

	// the engine reads the gain every time it records, so setting it is enough
	static IConsoleVariable* MicGain = IConsoleManager::Get().FindConsoleVariable(TEXT("voice.MicInputGain"));
	const float Gain = FMath::Clamp(UPlayerOptions::Get()->MicrophoneGain, UPlayerOptions::MinMicrophoneGain, UPlayerOptions::MaxMicrophoneGain);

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
	// 화면 감마를 높이면 어두운 부분이 밝아집니다. 1이면 엔진 기본값 그대로입니다.
	const float Gamma = BaseDisplayGamma * FMath::Clamp(UPlayerOptions::Get()->Brightness, UPlayerOptions::MinBrightness, UPlayerOptions::MaxBrightness);

	if (GEngine && GEngine->DisplayGamma != Gamma)
	{
		GEngine->DisplayGamma = Gamma;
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

void UPlayerOptionsSubsystem::ApplyVolume()
{
	UWorld* World = GetWorld();
	FAudioDeviceHandle AudioDevice = World->GetAudioDevice();

	if (!AudioDevice)
	{
		return;
	}

	const float Volume = FMath::Clamp(UPlayerOptions::Get()->MasterVolume, UPlayerOptions::MinVolume, UPlayerOptions::MaxVolume);

	// a world can come with a different audio device, which starts at full volume.
	// 판이 끝날 때 소리까지 줄이는 화면 페이드는 엔진이 이 장치의 전체 볼륨을 직접 0으로 내리고, 맵을 옮겨도 되돌리지 않습니다.
	// 그래서 새 맵(로비)에 들어올 때마다 다시 적용합니다. 같은 맵 안에서는 건드리지 않아 페이드가 그대로 이어집니다.
	if (AudioDevice.GetDeviceID() != AppliedVolumeDeviceId || Volume != AppliedVolume || World != AppliedVolumeWorld.Get())
	{
		AudioDevice->SetTransientPrimaryVolume(Volume);
		AppliedVolumeDeviceId = AudioDevice.GetDeviceID();
		AppliedVolume = Volume;
		AppliedVolumeWorld = World;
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
		UE_LOG(Loggogameso, Warning, TEXT("[Options] Microphone '%s' is not available, using the system default"), *Device);
		bChanged = Capture->ChangeDevice(FString(), SampleRate, NumChannels);
	}

	if (bChanged && bWasCapturing)
	{
		Capture->Start();
	}

	UE_LOG(Loggogameso, Log, TEXT("[Options] Microphone set to %s"), Device.IsEmpty() ? TEXT("system default") : *Device);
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
		UE_LOG(Loggogameso, Log, TEXT("[Options] Speakers set to %s"), Result.RequestedDeviceId.IsEmpty() ? TEXT("system default") : *Result.RequestedDeviceId);
	}
	else
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Options] Could not switch speakers to %s"), *Result.RequestedDeviceId);
	}
}
