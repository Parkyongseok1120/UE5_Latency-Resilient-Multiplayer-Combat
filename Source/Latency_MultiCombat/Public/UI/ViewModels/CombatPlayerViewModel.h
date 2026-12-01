#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Data/CombatTypes.h"
#include "CombatPlayerViewModel.generated.h"

class UHealthComponent;
class UWeaponAmmoComponent;
class ACombatPlayerState;

// 로컬 플레이어 HUD 상태. 모델(HealthComponent·PlayerState·무기 컴포넌트)의 변경 알림으로만 갱신된다.
UCLASS(BlueprintType, DisplayName = "Combat Player Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatPlayerViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetVitals(const UHealthComponent* HealthComponent);
	void SetPlayerStats(const ACombatPlayerState* PlayerState);
	void SetAmmo(const UWeaponAmmoComponent* Ammo);
	void SetFireMode(bool bAutomatic);
	void SetCombatState(ECombatState State);
	void SetHasWeapon(bool bInHasWeapon);
	void NotifyHitConfirmed();

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Health")
	float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	float GetHealth() const { return Health; }
	bool IsDead() const { return bIsDead; }
	int32 GetMagazineAmmo() const { return MagazineAmmo; }
	int32 GetKills() const { return Kills; }
	bool IsAutomaticFire() const { return bAutomaticFire; }
	bool IsReloading() const { return bReloading; }
	int32 GetHitConfirmCount() const { return HitConfirmCount; }

	static FText GetTeamDisplayName(ETeamSide Team);
	static FLinearColor GetTeamDisplayColor(ETeamSide Team);

private:
	void RefreshCrosshair();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health", meta = (AllowPrivateAccess = "true"))
	float Health = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health", meta = (AllowPrivateAccess = "true"))
	float MaxHealth = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health", meta = (AllowPrivateAccess = "true"))
	float Armor = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health", meta = (AllowPrivateAccess = "true"))
	bool bIsDead = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Team", meta = (AllowPrivateAccess = "true"))
	FText TeamName;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Team", meta = (AllowPrivateAccess = "true"))
	FLinearColor TeamColor = FLinearColor::White;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Score", meta = (AllowPrivateAccess = "true"))
	int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Score", meta = (AllowPrivateAccess = "true"))
	int32 Deaths = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	bool bHasWeapon = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	int32 MagazineAmmo = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	int32 ReserveAmmo = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	bool bAutomaticFire = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	bool bReloading = false;
	// 무기 있음 && 생존. 크로스헤어 Visibility에 바인딩한다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	bool bCrosshairVisible = false;
	// 서버 명중 확인마다 1 증가. View는 값 변경 이벤트로 히트마커 애니메이션을 재생한다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	int32 HitConfirmCount = 0;

	ECombatState CombatState = ECombatState::Idle;
};
