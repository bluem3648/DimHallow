#include "Variant_Horror/HitEffectComponent.h"
#include "Variant_Horror/UI/HitEffectWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Monster/MonsterBase.h"

UHitEffectComponent::UHitEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// needed to reach the owning player from the server
	SetIsReplicatedByDefault(true);
}

void UHitEffectComponent::BeginPlay()
{
	Super::BeginPlay();

	// damage is only processed on the server
	if (GetOwner()->HasAuthority())
	{
		GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UHitEffectComponent::OnOwnerTakeAnyDamage);
	}
}

void UHitEffectComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HitEffectWidget)
	{
		HitEffectWidget->RemoveFromParent();
		HitEffectWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UHitEffectComponent::OnOwnerTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// a monster only ever downs a player at the end of an execution, which has its own waking up instead
	if (Damage > 0.0f && !Cast<AMonsterBase>(DamageCauser))
	{
		ClientPlayHitEffect();
	}
}

void UHitEffectComponent::ClientPlayHitEffect_Implementation()
{
	PlayHitEffect();
}

void UHitEffectComponent::PlayHitEffect()
{
	// only the player who was hit sees the effect
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;

	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	if (!HitEffectWidget)
	{
		HitEffectWidget = CreateWidget<UHitEffectWidget>(PC, UHitEffectWidget::StaticClass());

		if (!HitEffectWidget)
		{
			return;
		}

		// draw over the rest of the UI without blocking input
		HitEffectWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		HitEffectWidget->AddToPlayerScreen(100);
	}

	HitEffectWidget->Play(HitEffectColor, HitEffectMaxOpacity, HitEffectDuration, HitEffectEdgeSize);
}

float UHitEffectComponent::GetCurrentOpacity() const
{
	return HitEffectWidget ? HitEffectWidget->GetCurrentOpacity() : 0.0f;
}
