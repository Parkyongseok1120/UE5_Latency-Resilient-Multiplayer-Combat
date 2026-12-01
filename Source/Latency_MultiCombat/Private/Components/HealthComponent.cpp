#include "Components/HealthComponent.h"
#include "Data/CombatRules.h"
#include "Net/UnrealNetwork.h"

UHealthComponent::UHealthComponent()
{
	SetIsReplicatedByDefault(true);
	const FCharacterStats Defaults;
	CurrentHealth = MaxHealth = Defaults.MaxHealth;
	ArmorAbsorptionRatio = Defaults.ArmorAbsorptionRatio;
}

void UHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHealthComponent, CurrentHealth);
	DOREPLIFETIME(UHealthComponent, CurrentArmor);
	DOREPLIFETIME(UHealthComponent, MaxHealth);
	DOREPLIFETIME(UHealthComponent, bIsDead);
}

void UHealthComponent::InitializeForSpawn(const FCharacterStats& Stats)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	const FCharacterStats Resolved = FCombatRules::NormalizeCharacterStats(Stats);
	MaxHealth = Resolved.MaxHealth;
	SpawnArmor = Resolved.MaxArmor;
	ArmorAbsorptionRatio = Resolved.ArmorAbsorptionRatio;
	ResetForRespawn();
}

void UHealthComponent::ResetForRespawn()
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	CurrentHealth = MaxHealth;
	CurrentArmor = SpawnArmor;
	bIsDead = false;
	BroadcastVitalsChanged();
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::ApplyDamage(float Amount)
{
	if (!GetOwner()->HasAuthority() || bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return;
	}
	const float Absorbed = FMath::Min(CurrentArmor, Amount * ArmorAbsorptionRatio);
	CurrentArmor -= Absorbed;
	CurrentHealth = FMath::Max(0.f, CurrentHealth - (Amount - Absorbed));
	if (CurrentHealth <= 0.f)
	{
		MarkDead();
	}
	BroadcastVitalsChanged();
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::MarkDead()
{
	if (!GetOwner()->HasAuthority() || bIsDead)
	{
		return;
	}
	bIsDead = true;
	OnDeath.Broadcast();
	BroadcastVitalsChanged();
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::Heal(float Amount)
{
	if (!GetOwner()->HasAuthority() || bIsDead || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return;
	}
	CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + Amount);
	BroadcastVitalsChanged();
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::RestoreExperimentVitals(const FCharacterStats& Stats, float Health, float Armor)
{
	if (!GetOwner()->HasAuthority() || bIsDead || !FMath::IsFinite(Health) || !FMath::IsFinite(Armor))
	{
		return;
	}
	const FCharacterStats Resolved = FCombatRules::NormalizeCharacterStats(Stats);
	MaxHealth = Resolved.MaxHealth;
	SpawnArmor = Resolved.MaxArmor;
	ArmorAbsorptionRatio = Resolved.ArmorAbsorptionRatio;
	CurrentHealth = FMath::Clamp(Health, 1.f, MaxHealth);
	CurrentArmor = FMath::Clamp(Armor, 0.f, SpawnArmor);
	BroadcastVitalsChanged();
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::OnRep_Vitals()
{
	BroadcastVitalsChanged();
}

void UHealthComponent::BroadcastVitalsChanged()
{
	OnVitalsChanged.Broadcast(this);
}
