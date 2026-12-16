#include "Monster/HealthComponent.h"
#include "DimhallowCharacter.h"
#include "Monster/MonsterBase.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	SetIsReplicatedByDefault(true);
}

void UHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UHealthComponent, CurrentHealth);
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// damage is only processed on the server
	if (GetOwner()->HasAuthority())
	{
		CurrentHealth = MaxHealth;

		GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::OnOwnerTakeAnyDamage);
	}
}

void UHealthComponent::OnOwnerTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// ignore if already dead
	if (!GetOwner()->HasAuthority() || !FMath::IsFinite(Damage) || Damage <= 0.0f || IsDead())
	{
		return;
	}

	const auto* Player = Cast<ADimhallowCharacter>(GetOwner());
	if (Player && !Player->CanPlay()) return;
	// 기획: 플레이어 체력 100. 동료 총 등은 맞은 만큼 깎이고 0이면 기절, 괴물에게 맞으면 지금처럼 한 번에 기절합니다
	const bool bFatal = bAnyHitIsFatal || Cast<AMonsterBase>(DamageCauser) || Cast<AMonsterBase>(InstigatedBy ? InstigatedBy->GetPawn() : nullptr);
	CurrentHealth = bFatal ? 0.0f : FMath::Max(CurrentHealth - Damage, 0.0f);

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (IsDead())
	{
		OnDeath.Broadcast();
	}
}

void UHealthComponent::OnRep_CurrentHealth(float OldHealth)
{
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (IsDead())
	{
		OnDeath.Broadcast();
	}
	else if (OldHealth <= 0.0f)
	{
		OnRevived.Broadcast();
	}
}

bool UHealthComponent::Revive(float HealthFraction)
{
	if (!GetOwner()->HasAuthority() || !IsDead())
	{
		return false;
	}

	// always come back with some health so the owner isn't dead again right away
	CurrentHealth = FMath::Max(MaxHealth * FMath::Clamp(HealthFraction, 0.0f, 1.0f), 1.0f);

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	OnRevived.Broadcast();

	return true;
}
