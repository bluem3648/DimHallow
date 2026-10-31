#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Framework/Commands/InputChord.h"
#include "GameSettingsWidget.generated.h"

class UComboBoxString;
class UEditableText;
class USlider;
class UTextBlock;
class UVerticalBox;

/**
 *  Screen and graphics settings (window mode, resolution, frame limit, quality, vsync), and sound and control settings
 *  (microphone, speakers, volumes, aim sensitivity), applied and saved as soon as they change.
 *  Embedded in the title screen, and opened as a framed popup from the Tab menu in the lobby, room and game
 */
UCLASS()
class GOGAMESO_API UGameSettingsWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/**
	 *  Applies the saved settings once per game launch, ignoring window sizes given on the command line.
	 *  Until the player picks a resolution, uses the largest one the monitor supports, and keeps the frame limit at or below the monitor's refresh rate
	 */
	static void ApplyStartupScreenSettings();
	/** Highest refresh rate the monitor offers, or 60 when it can't be read. */
	static int32 GetMaxMonitorRefreshRate();
	/** What a key already does in the game, such as "이동", or empty when the key is free for push-to-talk. */
	static FString FindKeyUse(const FKey& Key);

	/** Shows the current settings in the dropdowns. */
	void RefreshSettings();

	/** Draws a dark frame with a heading and a close button around the settings, for use over the game. Set before the widget is added to the screen */
	UPROPERTY(EditDefaultsOnly, Category="Settings")
	bool bPopup = false;

	/** Frame rate limits offered in the settings, in order. Values at or above the monitor's refresh rate are left out and the refresh rate itself is offered last */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 1))
	TArray<int32> FrameRateOptions = { 30, 60, 120, 144, 165, 240 };

	/** Broadcast when the popup's close button, Esc or Tab is pressed. */
	FSimpleMulticastDelegate OnCloseRequested;

protected:
	/** Builds the dropdown rows, and the popup frame when bPopup is set. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Fills the dropdowns with the current settings. */
	virtual void NativeConstruct() override;
	/** Saves slider values that were changed without being released, such as with the keyboard. */
	virtual void NativeDestruct() override;
	/** Hides the key notice after a while. */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Esc and Tab close the popup. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** Builds the text shown for each dropdown entry and for the picked entry. */
	UFUNCTION() class UWidget* MakeDropdownItem(FString Item);
	/** Applies and saves the screen mode picked from the dropdown. */
	UFUNCTION() void HandleWindowModeSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the screen resolution picked from the dropdown. */
	UFUNCTION() void HandleResolutionSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the frame rate limit picked from the dropdown. */
	UFUNCTION() void HandleFrameRateSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the graphics quality preset picked from the dropdown. */
	UFUNCTION() void HandleQualitySelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the vertical synchronization picked from the dropdown. */
	UFUNCTION() void HandleVSyncSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Records with the microphone picked from the dropdown. */
	UFUNCTION() void HandleMicrophoneSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Switches between an open microphone and push-to-talk. */
	UFUNCTION() void HandleTalkModeSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Saves the key picked for push-to-talk. A key the game already uses is refused with a notice of what it does. */
	UFUNCTION() void HandlePushToTalkKeySelected(FInputChord SelectedKey);
	/** Plays sound on the speakers picked from the dropdown. */
	UFUNCTION() void HandleSpeakerSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Fills the speaker dropdown once the engine has listed the playback devices. */
	UFUNCTION() void HandleSpeakersListed(const TArray<FAudioOutputDeviceInfo>& Devices);
	/** Applies the microphone volume while its slider moves. */
	UFUNCTION() void HandleMicrophoneVolumeChanged(float Value);
	/** Applies the game volume while its slider moves. */
	UFUNCTION() void HandleVolumeChanged(float Value);
	/** Applies the aim sensitivity while its slider moves. */
	UFUNCTION() void HandleAimSensitivityChanged(float Value);
	/** Applies and saves an aim sensitivity typed beside the slider, kept within the slider's range. */
	UFUNCTION() void HandleAimSensitivityTyped(const FText& Text, ETextCommit::Type CommitType);
	/** Saves the slider values once a slider is let go. */
	UFUNCTION() void HandleSliderReleased();
	/** Asks the owner to close the popup. */
	UFUNCTION() void HandleClose();
	/** Applies and saves the screen mode and resolution. */
	void ApplyScreenSettings();
	/** Applies the sound options right away and remembers to save them. */
	void ApplySoundOptions();
	/** Shows each slider's value beside it. */
	void RefreshSliderValues();

	/** Dropdown listing fullscreen, borderless window and windowed mode. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> WindowModeBox;
	/** Dropdown listing the resolutions the monitor supports. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> ResolutionBox;
	/** Dropdown listing the frame rate limits up to the monitor's refresh rate. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> FrameRateBox;
	/** Dropdown listing the graphics quality presets. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> QualityBox;
	/** Dropdown turning vertical synchronization on or off. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> VSyncBox;
	/** Resolutions shown in the resolution dropdown, in the same order. */
	TArray<FIntPoint> Resolutions;

	/** Dropdown listing the microphones connected to this computer. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> MicrophoneBox;
	/** Dropdown choosing an open microphone or push-to-talk. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> TalkModeBox;
	/** Button that shows the push-to-talk key and takes the next key pressed after it is clicked. */
	UPROPERTY(Transient) TObjectPtr<class UInputKeySelector> PushToTalkKeySelector;
	/** Line under the push-to-talk key telling what a key picked for it is already used for. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KeyNoticeText;
	/** How long the key notice stays up. */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 0.5, Units = "s"))
	float KeyNoticeDuration = 3.0f;
	/** Time left before the key notice is hidden. */
	float KeyNoticeTime = 0.f;
	/** Set while the key selector is put back to the saved key, which reports the key as picked again. */
	bool bRestoringKey = false;
	/** Dropdown listing the speakers and headphones connected to this computer. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> SpeakerBox;
	/** Slider for how loud the player's own microphone is sent. */
	UPROPERTY(Transient) TObjectPtr<USlider> MicrophoneVolumeSlider;
	/** Slider for the volume of every sound in the game. */
	UPROPERTY(Transient) TObjectPtr<USlider> VolumeSlider;
	/** Slider for mouse and gamepad look speed. */
	UPROPERTY(Transient) TObjectPtr<USlider> AimSensitivitySlider;
	/** Value shown to the right of each slider. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MicrophoneVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeText;
	/** Field beside the aim sensitivity slider that shows the value and also takes a typed one. */
	UPROPERTY(Transient) TObjectPtr<UEditableText> AimSensitivityInput;
	/** Speaker ids shown in the speaker dropdown, in the same order. Empty for the system default */
	TArray<FString> SpeakerDeviceIds;
	/** Set while a slider has changed an option that hasn't been saved yet. */
	bool bOptionsDirty = false;
};
