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

/** Steps a settings dropdown to its previous or next entry when one of the ‹ › marks beside it is clicked. */
UCLASS()
class DIMHALLOW_API USettingsDropdownStepper : public UObject
{
	GENERATED_BODY()
public:
	/** Dropdown this mark steps through. */
	UPROPERTY() TObjectPtr<UComboBoxString> Box;
	/** -1 for the previous entry, +1 for the next. Wraps around at either end */
	int32 Direction = 1;
	/** Selects the neighbouring entry and reports it as picked by the player, so the setting applies and saves. */
	UFUNCTION() void Step();
};

/**
 *  Screen and graphics settings (window mode, resolution, frame limit, quality, vsync), and sound and control settings
 *  (microphone, speakers, volumes, aim sensitivity), applied and saved as soon as they change.
 *  Embedded in the title screen, and opened as a framed popup from the Tab menu in the lobby, room and game
 */
UCLASS()
class DIMHALLOW_API UGameSettingsWidget : public UUserWidget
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

	/** Width of every value box between its ‹ › marks, just wide enough for the system default device's name. Sliders and the key box match it */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 100))
	float DropdownWidth = 200.f;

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
	/** Shows or hides the HUD. */
	UFUNCTION() void HandleHUDSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Shows or hides the monsters on the field map. */
	UFUNCTION() void HandleMapMonstersSelected(FString Item, ESelectInfo::Type SelectionType);
	UFUNCTION() void HandleVoiceMimicSelected(FString Item, ESelectInfo::Type SelectionType);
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
	/** Applies the voice chat volume while its slider moves. */
	UFUNCTION() void HandleVoiceVolumeChanged(float Value);
	/** Apply each sound category's volume while its slider moves. */
	UFUNCTION() void HandleMonsterVolumeChanged(float Value);
	UFUNCTION() void HandleEffectsVolumeChanged(float Value);
	UFUNCTION() void HandleAmbientVolumeChanged(float Value);
	UFUNCTION() void HandleMenuVolumeChanged(float Value);
	/** Applies the brightness while its slider moves. */
	UFUNCTION() void HandleBrightnessChanged(float Value);
	/** Applies the field of view while its slider moves. */
	UFUNCTION() void HandleFieldOfViewChanged(float Value);
	/** Shows the microphone level, recording on its own while voice chat isn't. */
	void UpdateMicrophoneTest(float DeltaTime);
	/** Starts recording, stops recording and plays it back, or stops the playback, depending on the test's state. */
	UFUNCTION() void HandleMicrophoneTestClicked();
	/** Ends the test recording and plays it back. */
	void FinishMicrophoneRecording();
	/** Stops the test playback and returns the button to its idle look. */
	void StopMicrophonePlayback();
	/** Fills the time the engine skipped as silence, leaving room for the bytes about to be added. */
	void PadMicrophoneRecording(int32 IncomingBytes);
	/** Draws the test button's icon for the current state. */
	void RefreshMicrophoneTestButton();
	/** Stops the settings' own microphone recording. */
	void StopMicrophoneTest();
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
	/** Dropdowns turning the HUD and the monsters on the field map on or off. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> HUDBox;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> MapMonstersBox;
	/** Dropdown letting a frightened character repeat this player's recorded voice to the others. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> VoiceMimicBox;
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
	/** Slider for how loud the other players' voices play. */
	UPROPERTY(Transient) TObjectPtr<USlider> VoiceVolumeSlider;
	/** Sliders for each sound category, on top of the volume of every sound. */
	UPROPERTY(Transient) TObjectPtr<USlider> MonsterVolumeSlider;
	UPROPERTY(Transient) TObjectPtr<USlider> EffectsVolumeSlider;
	UPROPERTY(Transient) TObjectPtr<USlider> AmbientVolumeSlider;
	UPROPERTY(Transient) TObjectPtr<USlider> MenuVolumeSlider;
	/** Slider for mouse and gamepad look speed. */
	UPROPERTY(Transient) TObjectPtr<USlider> AimSensitivitySlider;
	/** Value shown to the right of each slider. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MicrophoneVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VoiceVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MonsterVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EffectsVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AmbientVolumeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MenuVolumeText;
	/** Field beside the aim sensitivity slider that shows the value and also takes a typed one. */
	UPROPERTY(Transient) TObjectPtr<UEditableText> AimSensitivityInput;
	/** Speaker ids shown in the speaker dropdown, in the same order. Empty for the system default */
	TArray<FString> SpeakerDeviceIds;
	/** Slider for the screen brightness, and its value. */
	UPROPERTY(Transient) TObjectPtr<USlider> BrightnessSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BrightnessText;
	/** Slider for the camera's field of view, and its value. */
	UPROPERTY(Transient) TObjectPtr<USlider> FieldOfViewSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FieldOfViewText;
	/** Bar that fills with the microphone level. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> MicrophoneTestBar;
	/** Microphone level, from 0 to 1, at which the test bar is full. */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 0.001, ClampMax = 1))
	float MicrophoneTestFullLevel = 0.15f;
	/** Smoothed fill of the test bar. */
	float MicrophoneTestPercent = 0.f;
	/** The settings' own microphone recording, used while voice chat isn't recording, and the device it records. */
	TSharedPtr<class IVoiceCapture> TestCapture;
	FString TestCaptureDevice;
	/** Receives the test recording so its buffer doesn't overflow. */
	TArray<uint8> TestBuffer;
	/** What the microphone test is doing. */
	enum class EMicrophoneTestState : uint8 { Idle, Recording, Playing };
	EMicrophoneTestState MicrophoneTestState = EMicrophoneTestState::Idle;
	/** Button right of the test bar, and the shape drawn on it. */
	UPROPERTY(Transient) TObjectPtr<class UButton> MicrophoneTestButton;
	UPROPERTY(Transient) TObjectPtr<class UImage> MicrophoneTestIcon;
	/** Longest test recording. Recording stops and plays back on its own at this length. */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 1, Units = "s"))
	float MaxMicrophoneTestSeconds = 10.f;
	/** 16-bit sound recorded for the test. */
	TArray<uint8> RecordedVoice;
	/** Plays the test recording back. */
	UPROPERTY(Transient) TObjectPtr<class USoundWaveProcedural> PlaybackWave;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> PlaybackAudio;
	/** Time left until the playback has finished. */
	float PlaybackTimeLeft = 0.f;
	/** Time since the test recording started. */
	float MicrophoneRecordingTime = 0.f;
	/** Set while a slider has changed an option that hasn't been saved yet. */
	bool bOptionsDirty = false;

	/** Draws the frame's corner marks, the heading underline, the microphone level bars and the close button's hover arrow. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	/** Fades the label brightness of each hovered row and the close button's hover arrow. */
	void UpdateHoverHighlights(float DeltaTime);
	/** Speed of the hover arrow fade; higher is snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Settings|Look", meta = (ClampMin = 0.1)) float HoverAnimSpeed = 14.0f;
	/** Number of bars in the microphone level meter. */
	UPROPERTY(EditDefaultsOnly, Category="Settings|Look", meta = (ClampMin = 2)) int32 MicrophoneMeterBars = 14;
	/** Keeps the ‹ › steppers alive for as long as the widget. */
	UPROPERTY(Transient) TArray<TObjectPtr<USettingsDropdownStepper>> Steppers;
	/** One entry per setting row: the row, its name, and how highlighted it is (0 to 1). */
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> SettingRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> SettingLabels;
	TArray<float> RowHighlight;
	/** Resolution dropdown together with its ‹ › marks, disabled as one in borderless fullscreen. */
	UPROPERTY(Transient) TObjectPtr<UWidget> ResolutionControl;
	/** Popup frame, for the corner marks. */
	UPROPERTY(Transient) TObjectPtr<UWidget> FrameWidget;
	/** Empty space under the heading where its scratched underline is drawn. */
	UPROPERTY(Transient) TObjectPtr<UWidget> HeadingUnderline;
	/** Close button, the space its hover arrow grows into, and how highlighted it is. */
	UPROPERTY(Transient) TObjectPtr<class UButton> CloseButton;
	UPROPERTY(Transient) TObjectPtr<class USizeBox> CloseArrowSpace;
	float CloseHighlight = 0.f;
};
