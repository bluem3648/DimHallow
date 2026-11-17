#include "Items/MusicBoxItem.h"
#include "Monster/SoundSourceComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMusicBoxItem::AMusicBoxItem()
{
	SoundSource = CreateDefaultSubobject<USoundSourceComponent>(TEXT("SoundSource"));
	SoundSource->bCalmsMonsters = true;

	// 블루프린트에서 다른 소리로 바꿀 수 있습니다.
	static ConstructorHelpers::FObjectFinder<USoundBase> MusicBoxSound(TEXT("/Game/Audio/Items/MusicBox_Loop.MusicBox_Loop"));
	if (MusicBoxSound.Succeeded())
	{
		SoundSource->Sound = MusicBoxSound.Object;
	}

	InteractionText = NSLOCTEXT("Item", "PickupMusicBox", "오르골 줍기");
	DisplayName = NSLOCTEXT("Item", "MusicBox", "오르골");
}

FText AMusicBoxItem::GetSlotLabel() const
{
	return SoundSource->IsPlaying()
		? FText::Format(NSLOCTEXT("Item", "MusicBoxPlaying", "{0} (재생 중)"), DisplayName)
		: DisplayName;
}

void AMusicBoxItem::StartUse()
{
	SoundSource->SetPlaying(true);
}

void AMusicBoxItem::StopUse()
{
	SoundSource->SetPlaying(false);
}
