#include "CombatHUD.h"
#include "CombatCharacter.h"
#include "CombatGameState.h"
#include "CombatPlayerController.h"
#include "CombatPlayerState.h"
#include "CombatWeapon.h"
#include "Components/HealthComponent.h"
#include "Components/WeaponAmmoComponent.h"
#include "Components/WeaponFireComponent.h"
#include "Data/CombatExperimentPresetsDataAsset.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "UI/ViewModels/CombatTelemetryViewModel.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "UI/Widgets/CombatRootLayout.h"
#include "Blueprint/UserWidget.h"

ACombatHUD::ACombatHUD()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ACombatHUD::BeginPlay()
{
	Super::BeginPlay();
	if (!PlayerOwner || !PlayerOwner->IsLocalController())
	{
		return;
	}
	CreateViewModels();
	const UCombatUISettings* Settings = GetDefault<UCombatUISettings>();
	GetWorldTimerManager().SetTimer(
		RefreshTimer, this, &ACombatHUD::RefreshViewModels, FMath::Max(0.02f, Settings->TelemetryRefreshInterval), true);
	// PlayerController::MyHUD가 지정된 뒤에 위젯을 만들어야 Resolver가 이 HUD를 찾는다.
	GetWorldTimerManager().SetTimerForNextTick(this, &ACombatHUD::CreateWidgets);
}

void ACombatHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RefreshTimer);
	UnbindAll();
	if (MatchViewModel)
	{
		MatchViewModel->ClearRoster();
	}
	// 루트 레이아웃은 UI 매니저 것이므로 이 HUD가 올린 화면만 내린다(맵 이동이면 매니저가 레이아웃째 버린다).
	for (const TWeakObjectPtr<UCommonActivatableWidget>& Widget : {GameMenuWidget, GameHUDWidget})
	{
		if (UCommonActivatableWidget* Active = Widget.Get(); Active && Active->IsActivated())
		{
			Active->DeactivateWidget();
		}
	}
	if (UCombatActivatableWidget* Controls = ExperimentControlsWidget.Get(); Controls && Controls->IsActivated())
	{
		Controls->DeactivateWidget();
	}
	Super::EndPlay(EndPlayReason);
}

void ACombatHUD::CreateViewModels()
{
	const UCombatUISettings* Settings = GetDefault<UCombatUISettings>();
	ExperimentPresets = Settings->ExperimentPresets.LoadSynchronous();
	ACombatPlayerController* PC = Cast<ACombatPlayerController>(PlayerOwner);
	PlayerViewModel = NewObject<UCombatPlayerViewModel>(this);
	MatchViewModel = NewObject<UCombatMatchViewModel>(this);
	ExperimentViewModel = NewObject<UCombatExperimentViewModel>(this);
	ExperimentViewModel->Initialize(PC, ExperimentPresets);
	TelemetryViewModel = NewObject<UCombatTelemetryViewModel>(this);
	TelemetryViewModel->Initialize(PC);
	RefreshBindings();
}

void ACombatHUD::CreateWidgets()
{
	// 헤드리스 서버·nullrhi 클라이언트·자동화 테스트에서는 ViewModel만 유지한다.
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(this);
	if (!PlayerOwner || !FApp::CanEverRender() || !UI || GameHUDWidget.IsValid())
	{
		return;
	}
	const UCombatUISettings* Settings = GetDefault<UCombatUISettings>();
	ExperimentControlsClass = Settings->ExperimentControlsClass.LoadSynchronous();
	if (const TSubclassOf<UCombatActivatableWidget> GameHUDClass = Settings->GameHUDClass.LoadSynchronous())
	{
		GameHUDWidget = UI->PushContentToLayer(PlayerOwner, ECombatUILayer::Game, GameHUDClass);
	}
}

UCombatRootLayout* ACombatHUD::GetRootLayout() const
{
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(this);
	return UI && PlayerOwner ? UI->GetRootLayout(PlayerOwner) : nullptr;
}

void ACombatHUD::SetGameMenuOpen(bool bOpen)
{
	if (bOpen == IsGameMenuOpen())
	{
		return;
	}
	if (!bOpen)
	{
		if (UCommonActivatableWidget* Widget = GameMenuWidget.Get(); Widget && Widget->IsActivated())
		{
			Widget->DeactivateWidget();
		}
		GameMenuWidget.Reset();
		return;
	}
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(this);
	const TSoftClassPtr<UCombatActivatableWidget>& MenuClass = GetDefault<UCombatUISettings>()->GameMenuClass;
	if (!UI || !PlayerOwner || MenuClass.IsNull() || bGameMenuLoading)
	{
		return;
	}
	if (ACombatPlayerController* PC = Cast<ACombatPlayerController>(PlayerOwner))
	{
		PC->ReleaseCombatInput();
	}
	bGameMenuLoading = true;
	UI->PushStreamedContentToLayer(PlayerOwner, ECombatUILayer::Menu,
		TSoftClassPtr<UCommonActivatableWidget>(MenuClass.ToSoftObjectPath()),
		[WeakHUD = TWeakObjectPtr<ACombatHUD>(this)](UCommonActivatableWidget* Widget)
		{
			if (ACombatHUD* HUD = WeakHUD.Get())
			{
				HUD->bGameMenuLoading = false;
				HUD->GameMenuWidget = Widget;
			}
		});
}

bool ACombatHUD::IsGameMenuOpen() const
{
	const UCommonActivatableWidget* Widget = GameMenuWidget.Get();
	return bGameMenuLoading || (Widget && Widget->IsActivated());
}

UObject* ACombatHUD::FindViewModelForPlayer(const APlayerController* PlayerController, const UClass* ViewModelClass)
{
	if (!PlayerController || !ViewModelClass)
	{
		return nullptr;
	}
	// 메뉴 ViewModel은 맵과 상관없이 UI 매니저가 가진다(프런트엔드에는 이 HUD가 없다).
	if (UObject* MenuViewModel = UCombatUIManagerSubsystem::FindViewModelForPlayer(PlayerController, ViewModelClass))
	{
		return MenuViewModel;
	}
	if (const ACombatHUD* CombatHUD = Cast<ACombatHUD>(PlayerController->GetHUD()))
	{
		return CombatHUD->FindViewModel(ViewModelClass);
	}
	if (UWorld* World = PlayerController->GetWorld())
	{
		for (TActorIterator<ACombatHUD> It(World); It; ++It)
		{
			if (It->PlayerOwner == PlayerController)
			{
				return It->FindViewModel(ViewModelClass);
			}
		}
	}
	return nullptr;
}

UObject* ACombatHUD::FindViewModel(const UClass* ViewModelClass) const
{
	UObject* const Candidates[] = {PlayerViewModel, MatchViewModel, ExperimentViewModel, TelemetryViewModel};
	for (UObject* Candidate : Candidates)
	{
		if (Candidate && Candidate->IsA(ViewModelClass))
		{
			return Candidate;
		}
	}
	return nullptr;
}

void ACombatHUD::SetTelemetryPanelOpen(bool bOpen)
{
	if (!ExperimentViewModel)
	{
		return;
	}
	ExperimentViewModel->SetPanelOpen(bOpen);
	if (!bOpen)
	{
		SetExperimentControlsOpen(false);
	}
}

bool ACombatHUD::IsTelemetryPanelOpen() const
{
	return ExperimentViewModel && ExperimentViewModel->IsPanelOpen();
}

void ACombatHUD::SetExperimentControlsOpen(bool bOpen)
{
	if (!ExperimentViewModel || bOpen == ExperimentViewModel->IsControlsOpen())
	{
		return;
	}
	ACombatPlayerController* PC = Cast<ACombatPlayerController>(PlayerOwner);
	if (bOpen)
	{
		ExperimentViewModel->SetPanelOpen(true);
		if (PC)
		{
			PC->ReleaseCombatInput();
		}
		ExperimentViewModel->SetControlsOpen(true);
		if (UCombatRootLayout* RootLayout = GetRootLayout(); RootLayout && ExperimentControlsClass)
		{
			// 입력 모드(커서·이동/시점 차단)는 위젯의 GetDesiredInputConfig가 선언한다.
			ExperimentControlsWidget =
				Cast<UCombatActivatableWidget>(RootLayout->PushToLayer(ECombatUILayer::Menu, ExperimentControlsClass));
		}
		return;
	}
	ExperimentViewModel->SetControlsOpen(false);
	if (UCombatActivatableWidget* Widget = ExperimentControlsWidget.Get(); Widget && Widget->IsActivated())
	{
		Widget->DeactivateWidget();
	}
	ExperimentControlsWidget.Reset();
}

bool ACombatHUD::IsExperimentControlsOpen() const
{
	return ExperimentViewModel && ExperimentViewModel->IsControlsOpen();
}

void ACombatHUD::HandleExperimentControlsActivated(bool bActive)
{
	if (!bActive)
	{
		// Back/닫기 키로 위젯이 먼저 비활성화된 경우.
		ExperimentControlsWidget.Reset();
		if (ExperimentViewModel)
		{
			ExperimentViewModel->SetControlsOpen(false);
		}
	}
}

void ACombatHUD::RefreshViewModels()
{
	RefreshBindings();
	if (TelemetryViewModel)
	{
		TelemetryViewModel->Refresh();
	}
	if (ExperimentViewModel)
	{
		ExperimentViewModel->Refresh();
	}
}

// --- 바인딩 대상 추적: 값은 이벤트로 받고, "어떤 객체를 볼지"만 확인한다 ---

void ACombatHUD::RefreshBindings()
{
	if (!PlayerOwner || !PlayerViewModel)
	{
		return;
	}
	UWorld* World = GetWorld();
	ACombatGameState* GameState = World ? World->GetGameState<ACombatGameState>() : nullptr;
	if (BoundGameState.Get() != GameState)
	{
		BindGameState(GameState);
	}
	ACombatPlayerState* PlayerState = PlayerOwner->GetPlayerState<ACombatPlayerState>();
	if (BoundPlayerState.Get() != PlayerState || BoundHealth.Get() != (PlayerState ? PlayerState->Health.Get() : nullptr))
	{
		BindPlayerState(PlayerState);
	}
	ACombatCharacter* Character = Cast<ACombatCharacter>(PlayerOwner->GetPawn());
	const ACombatWeapon* Weapon = Character ? Character->GetWeapon() : nullptr;
	if (BoundCharacter.Get() != Character || BoundAmmo.Get() != (Weapon ? Weapon->Ammo.Get() : nullptr) ||
		BoundFire.Get() != (Weapon ? Weapon->Fire.Get() : nullptr))
	{
		BindWeapon(Character);
	}
}

void ACombatHUD::BindGameState(ACombatGameState* GameState)
{
	if (ACombatGameState* Previous = BoundGameState.Get())
	{
		Previous->OnMatchChanged.RemoveAll(this);
		Previous->OnRosterChanged.RemoveAll(this);
		Previous->OnExperimentChanged.RemoveAll(this);
	}
	BoundGameState = GameState;
	if (GameState)
	{
		GameState->OnMatchChanged.AddUObject(this, &ACombatHUD::HandleMatchChanged);
		GameState->OnRosterChanged.AddUObject(this, &ACombatHUD::HandleRosterChanged);
		GameState->OnExperimentChanged.AddUObject(this, &ACombatHUD::HandleExperimentChanged);
	}
	HandleMatchChanged(GameState);
	HandleRosterChanged(GameState);
	HandleExperimentChanged(GameState);
}

void ACombatHUD::BindPlayerState(ACombatPlayerState* PlayerState)
{
	if (ACombatPlayerState* Previous = BoundPlayerState.Get())
	{
		Previous->OnStatsChanged.RemoveAll(this);
	}
	if (UHealthComponent* PreviousHealth = BoundHealth.Get())
	{
		PreviousHealth->OnVitalsChanged.RemoveAll(this);
	}
	BoundPlayerState = PlayerState;
	BoundHealth = PlayerState ? PlayerState->Health.Get() : nullptr;
	if (PlayerState)
	{
		PlayerState->OnStatsChanged.AddUObject(this, &ACombatHUD::HandlePlayerStatsChanged);
	}
	if (UHealthComponent* Health = BoundHealth.Get())
	{
		Health->OnVitalsChanged.AddUObject(this, &ACombatHUD::HandleVitalsChanged);
	}
	HandlePlayerStatsChanged(PlayerState);
	HandleVitalsChanged(BoundHealth.Get());
	// 로스터의 "내 줄" 표시는 로컬 PlayerState가 정해진 뒤에 결정된다.
	HandleRosterChanged(BoundGameState.Get());
}

void ACombatHUD::BindWeapon(ACombatCharacter* Character)
{
	if (UWeaponAmmoComponent* PreviousAmmo = BoundAmmo.Get())
	{
		PreviousAmmo->OnAmmoChanged.RemoveAll(this);
	}
	if (UWeaponFireComponent* PreviousFire = BoundFire.Get())
	{
		PreviousFire->OnFireModeChanged.RemoveAll(this);
		PreviousFire->OnStateChanged.RemoveAll(this);
		PreviousFire->OnHitConfirmed.RemoveAll(this);
	}
	ACombatWeapon* Weapon = Character ? Character->GetWeapon() : nullptr;
	BoundCharacter = Character;
	BoundAmmo = Weapon ? Weapon->Ammo.Get() : nullptr;
	BoundFire = Weapon ? Weapon->Fire.Get() : nullptr;
	if (UWeaponAmmoComponent* Ammo = BoundAmmo.Get())
	{
		Ammo->OnAmmoChanged.AddUObject(this, &ACombatHUD::HandleAmmoChanged);
	}
	if (UWeaponFireComponent* Fire = BoundFire.Get())
	{
		Fire->OnFireModeChanged.AddUObject(this, &ACombatHUD::HandleFireModeChanged);
		Fire->OnStateChanged.AddUObject(this, &ACombatHUD::HandleWeaponStateChanged);
		Fire->OnHitConfirmed.AddUObject(this, &ACombatHUD::HandleHitConfirmed);
	}
	PlayerViewModel->SetHasWeapon(Weapon != nullptr);
	HandleAmmoChanged(BoundAmmo.Get());
	HandleFireModeChanged(BoundFire.IsValid() && BoundFire->IsAutomaticFire());
	HandleWeaponStateChanged(BoundFire.IsValid() ? BoundFire->GetCombatState() : ECombatState::Idle);
}

void ACombatHUD::UnbindAll()
{
	if (!PlayerViewModel)
	{
		return;
	}
	BindWeapon(nullptr);
	BindPlayerState(nullptr);
	BindGameState(nullptr);
}

// --- 모델 이벤트 → ViewModel ---

void ACombatHUD::HandleVitalsChanged(const UHealthComponent* Health)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->SetVitals(Health);
	}
}

void ACombatHUD::HandlePlayerStatsChanged(const ACombatPlayerState* PlayerState)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->SetPlayerStats(PlayerState);
	}
}

void ACombatHUD::HandleAmmoChanged(const UWeaponAmmoComponent* Ammo)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->SetAmmo(Ammo);
	}
}

void ACombatHUD::HandleFireModeChanged(bool bAutomatic)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->SetFireMode(bAutomatic);
	}
}

void ACombatHUD::HandleWeaponStateChanged(ECombatState State)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->SetCombatState(State);
	}
}

void ACombatHUD::HandleHitConfirmed(uint32 ShotId)
{
	if (PlayerViewModel)
	{
		PlayerViewModel->NotifyHitConfirmed();
	}
}

void ACombatHUD::HandleMatchChanged(const ACombatGameState* GameState)
{
	if (MatchViewModel)
	{
		MatchViewModel->SetMatch(GameState);
	}
}

void ACombatHUD::HandleRosterChanged(const ACombatGameState* GameState)
{
	if (MatchViewModel)
	{
		MatchViewModel->SetRoster(GameState, BoundPlayerState.Get());
	}
}

void ACombatHUD::HandleExperimentChanged(const ACombatGameState* GameState)
{
	if (ExperimentViewModel)
	{
		ExperimentViewModel->Refresh();
	}
}
