#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Data/CombatTypes.h"
#include "CombatHUD.generated.h"

class ACombatCharacter;
class ACombatGameState;
class ACombatPlayerState;
class UCombatActivatableWidget;
class UCombatExperimentPresetsDataAsset;
class UCombatExperimentViewModel;
class UCombatMatchViewModel;
class UCombatPlayerViewModel;
class UCombatRootLayout;
class UCombatTelemetryViewModel;
class UHealthComponent;
class UWeaponAmmoComponent;
class UWeaponFireComponent;

// 로컬 플레이어의 UI 바인더(MVVM의 Binder). 그리지 않는다.
// 1) ViewModel을 만들고 소유한다. 2) 모델(복제 상태)의 변경 알림을 구독해 ViewModel에 반영한다.
// 3) Project Settings > Combat UI에 지정된 WBP를 레이어에 올린다. 배치·스타일·바인딩은 전부 WBP 담당.
UCLASS()
class LATENCY_MULTICOMBAT_API ACombatHUD : public AHUD
{
	GENERATED_BODY()
public:
	ACombatHUD();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// WBP의 Resolver와 C++ 위젯이 소유 플레이어의 ViewModel을 찾을 때 사용한다.
	static UObject* FindViewModelForPlayer(const APlayerController* PlayerController, const UClass* ViewModelClass);
	template <typename T>
	static T* FindViewModelForPlayer(const APlayerController* PlayerController)
	{
		return Cast<T>(FindViewModelForPlayer(PlayerController, T::StaticClass()));
	}
	UObject* FindViewModel(const UClass* ViewModelClass) const;

	UCombatPlayerViewModel* GetPlayerViewModel() const { return PlayerViewModel; }
	UCombatMatchViewModel* GetMatchViewModel() const { return MatchViewModel; }
	UCombatExperimentViewModel* GetExperimentViewModel() const { return ExperimentViewModel; }
	UCombatTelemetryViewModel* GetTelemetryViewModel() const { return TelemetryViewModel; }
	const UCombatExperimentPresetsDataAsset* GetExperimentPresets() const { return ExperimentPresets; }
	UCombatRootLayout* GetRootLayout() const { return RootLayout; }

	void SetTelemetryPanelOpen(bool bOpen);
	bool IsTelemetryPanelOpen() const;
	void SetExperimentControlsOpen(bool bOpen);
	bool IsExperimentControlsOpen() const;
	void HandleExperimentControlsActivated(bool bActive);
	// 바인딩 대상(PlayerState·Pawn·무기·GameState)이 바뀌었는지 확인하고 측정값 VM을 갱신한다. 타이머로 호출된다.
	void RefreshViewModels();

private:
	void CreateViewModels();
	void CreateWidgets();
	void RefreshBindings();
	void BindGameState(ACombatGameState* GameState);
	void BindPlayerState(ACombatPlayerState* PlayerState);
	void BindWeapon(ACombatCharacter* Character);
	void UnbindAll();

	void HandleVitalsChanged(const UHealthComponent* Health);
	void HandlePlayerStatsChanged(const ACombatPlayerState* PlayerState);
	void HandleAmmoChanged(const UWeaponAmmoComponent* Ammo);
	void HandleFireModeChanged(bool bAutomatic);
	void HandleWeaponStateChanged(ECombatState State);
	void HandleHitConfirmed(uint32 ShotId);
	void HandleMatchChanged(const ACombatGameState* GameState);
	void HandleRosterChanged(const ACombatGameState* GameState);
	void HandleExperimentChanged(const ACombatGameState* GameState);

	UPROPERTY(Transient)
	TObjectPtr<UCombatPlayerViewModel> PlayerViewModel;
	UPROPERTY(Transient)
	TObjectPtr<UCombatMatchViewModel> MatchViewModel;
	UPROPERTY(Transient)
	TObjectPtr<UCombatExperimentViewModel> ExperimentViewModel;
	UPROPERTY(Transient)
	TObjectPtr<UCombatTelemetryViewModel> TelemetryViewModel;
	UPROPERTY(Transient)
	TObjectPtr<const UCombatExperimentPresetsDataAsset> ExperimentPresets;

	UPROPERTY(Transient)
	TObjectPtr<UCombatRootLayout> RootLayout;
	UPROPERTY(Transient)
	TSubclassOf<UCombatActivatableWidget> ExperimentControlsClass;
	TWeakObjectPtr<UCombatActivatableWidget> ExperimentControlsWidget;

	TWeakObjectPtr<ACombatGameState> BoundGameState;
	TWeakObjectPtr<ACombatPlayerState> BoundPlayerState;
	TWeakObjectPtr<UHealthComponent> BoundHealth;
	TWeakObjectPtr<ACombatCharacter> BoundCharacter;
	TWeakObjectPtr<UWeaponAmmoComponent> BoundAmmo;
	TWeakObjectPtr<UWeaponFireComponent> BoundFire;
	FTimerHandle RefreshTimer;
};
