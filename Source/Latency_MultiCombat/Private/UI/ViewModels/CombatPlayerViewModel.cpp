#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "CombatPlayerState.h"
#include "Components/HealthComponent.h"
#include "Components/WeaponAmmoComponent.h"

#define LOCTEXT_NAMESPACE "CombatHUD"

FText UCombatPlayerViewModel::GetTeamDisplayName(ETeamSide Team)
{
	switch (Team)
	{
		case ETeamSide::Red:
			return LOCTEXT("TeamRed", "레드팀");
		case ETeamSide::Blue:
			return LOCTEXT("TeamBlue", "블루팀");
		default:
			return LOCTEXT("TeamNeutral", "팀 배정 중");
	}
}

FLinearColor UCombatPlayerViewModel::GetTeamDisplayColor(ETeamSide Team)
{
	return Team == ETeamSide::Red ? FLinearColor(1.f, 0.28f, 0.28f)
		: Team == ETeamSide::Blue ? FLinearColor(0.32f, 0.62f, 1.f)
								  : FLinearColor::White;
}

void UCombatPlayerViewModel::SetVitals(const UHealthComponent* HealthComponent)
{
	const bool bHealthChanged = UE_MVVM_SET_PROPERTY_VALUE(Health, HealthComponent ? HealthComponent->GetHealth() : 0.f);
	const bool bMaxChanged =
		UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, HealthComponent ? HealthComponent->GetMaxHealth() : 0.f);
	if (bHealthChanged || bMaxChanged)
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
	}
	UE_MVVM_SET_PROPERTY_VALUE(Armor, HealthComponent ? HealthComponent->GetArmor() : 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(bIsDead, HealthComponent && HealthComponent->IsDead());
	RefreshCrosshair();
}

void UCombatPlayerViewModel::SetPlayerStats(const ACombatPlayerState* PlayerState)
{
	const ETeamSide Team = PlayerState ? PlayerState->Team : ETeamSide::Neutral;
	UE_MVVM_SET_PROPERTY_VALUE(TeamName, GetTeamDisplayName(Team));
	UE_MVVM_SET_PROPERTY_VALUE(TeamColor, GetTeamDisplayColor(Team));
	UE_MVVM_SET_PROPERTY_VALUE(Kills, PlayerState ? PlayerState->KillCount : 0);
	UE_MVVM_SET_PROPERTY_VALUE(Deaths, PlayerState ? PlayerState->DeathCount : 0);
}

void UCombatPlayerViewModel::SetAmmo(const UWeaponAmmoComponent* Ammo)
{
	UE_MVVM_SET_PROPERTY_VALUE(MagazineAmmo, Ammo ? Ammo->GetMagazineAmmo() : 0);
	UE_MVVM_SET_PROPERTY_VALUE(ReserveAmmo, Ammo ? Ammo->GetReserveAmmo() : 0);
}

void UCombatPlayerViewModel::SetFireMode(bool bAutomatic)
{
	UE_MVVM_SET_PROPERTY_VALUE(bAutomaticFire, bAutomatic);
}

void UCombatPlayerViewModel::SetCombatState(ECombatState State)
{
	CombatState = State;
	UE_MVVM_SET_PROPERTY_VALUE(bReloading, State == ECombatState::Reloading);
	RefreshCrosshair();
}

void UCombatPlayerViewModel::SetHasWeapon(bool bInHasWeapon)
{
	UE_MVVM_SET_PROPERTY_VALUE(bHasWeapon, bInHasWeapon);
	RefreshCrosshair();
}

void UCombatPlayerViewModel::NotifyHitConfirmed()
{
	UE_MVVM_SET_PROPERTY_VALUE(HitConfirmCount, HitConfirmCount + 1);
}

void UCombatPlayerViewModel::RefreshCrosshair()
{
	UE_MVVM_SET_PROPERTY_VALUE(bCrosshairVisible, bHasWeapon && !bIsDead && CombatState != ECombatState::Dead);
}

#undef LOCTEXT_NAMESPACE
