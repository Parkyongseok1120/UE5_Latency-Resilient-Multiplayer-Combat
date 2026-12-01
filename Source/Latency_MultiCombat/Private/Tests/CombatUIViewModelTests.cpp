#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "CombatTestWorld.h"
#include "CombatHUD.h"
#include "Data/CombatExperimentPresetsDataAsset.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"

// 모델의 변경 알림이 위젯 없이 ViewModel까지 도달하는지 검증한다(MVVM의 테스트 가능성).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatUIModelNotificationTest, "LatencyCombat.UI.ModelNotificationsDriveViewModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatUIModelNotificationTest::RunTest(const FString& Parameters)
{
	FFPSBaselineTestWorld Fixture;
	ACombatPlayerController* PC = Fixture.SpawnPlayer(FVector(0, 0, 300), ETeamSide::Red);
	PC->SetAsLocalPlayerController();
	PC->ClientSetHUD(ACombatHUD::StaticClass());
	ACombatHUD* HUD = Cast<ACombatHUD>(PC->GetHUD());
	UCombatPlayerViewModel* PlayerVM = HUD ? HUD->GetPlayerViewModel() : nullptr;
	UCombatMatchViewModel* MatchVM = HUD ? HUD->GetMatchViewModel() : nullptr;
	if (!TestNotNull(TEXT("HUD creates the player viewmodel"), PlayerVM) || !TestNotNull(TEXT("match viewmodel"), MatchVM))
	{
		return false;
	}
	HUD->RefreshViewModels();
	ACombatPlayerState* PS = PC->GetPlayerState<ACombatPlayerState>();
	ACombatCharacter* Character = CastChecked<ACombatCharacter>(PC->GetPawn());
	if (!TestNotNull(TEXT("Player state"), PS) || !TestNotNull(TEXT("Weapon"), Character->GetWeapon()))
	{
		return false;
	}

	int32 VitalsEvents = 0;
	PS->Health->OnVitalsChanged.AddLambda([&VitalsEvents](const UHealthComponent*) { ++VitalsEvents; });
	int32 HealthFieldEvents = 0;
	PlayerVM->AddFieldValueChangedDelegate(UCombatPlayerViewModel::FFieldNotificationClassDescriptor::Health,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
			[&HealthFieldEvents](UObject*, UE::FieldNotification::FFieldId) { ++HealthFieldEvents; }));

	const float Before = PS->Health->GetHealth();
	PS->Health->ApplyDamage(10.f);
	TestEqual(TEXT("Server write broadcasts one vitals event"), VitalsEvents, 1);
	TestTrue(TEXT("Damage lowers health"), PS->Health->GetHealth() < Before);
	TestEqual(TEXT("Viewmodel health follows the model"), PlayerVM->GetHealth(), PS->Health->GetHealth());
	TestEqual(TEXT("Health field notification fired once"), HealthFieldEvents, 1);
	PlayerVM->SetVitals(PS->Health);
	TestEqual(TEXT("Unchanged values do not notify the view"), HealthFieldEvents, 1);

	const int32 MagazineBefore = Character->GetWeapon()->Ammo->GetMagazineAmmo();
	Character->GetWeapon()->Ammo->ConsumeRound();
	TestEqual(TEXT("Ammo event updates the viewmodel"), PlayerVM->GetMagazineAmmo(), MagazineBefore - 1);

	const bool bAutomaticBefore = PlayerVM->IsAutomaticFire();
	Character->GetWeapon()->Fire->ToggleFireMode();
	TestEqual(TEXT("Fire mode event updates the viewmodel"), PlayerVM->IsAutomaticFire(),
		Character->GetWeapon()->Fire->IsAutomaticFire());
	TestNotEqual(TEXT("Fire mode actually toggled"), PlayerVM->IsAutomaticFire(), bAutomaticBefore);

	PS->AddKill();
	TestEqual(TEXT("Kill event updates the viewmodel"), PlayerVM->GetKills(), 1);

	ACombatGameState* GS = Fixture.World->GetGameState<ACombatGameState>();
	GS->AddKillToTeam(ETeamSide::Red);
	TestEqual(TEXT("Score event updates the match viewmodel"), MatchVM->GetRedScore(), 1);
	const TObjectPtr<UCombatRosterEntryViewModel>* Entry = MatchVM->GetRoster().FindByPredicate(
		[PS](const UCombatRosterEntryViewModel* Row) { return Row && Row->GetPlayerState() == PS; });
	if (TestNotNull(TEXT("Roster contains the local player"), Entry))
	{
		TestEqual(TEXT("Roster row follows health"), (*Entry)->GetHealth(), PS->Health->GetHealth());
		TestEqual(TEXT("Roster row follows kills"), (*Entry)->GetKills(), 1);
	}

	PS->Health->ApplyDamage(10000.f);
	TestTrue(TEXT("Death reaches the viewmodel"), PlayerVM->IsDead());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatExperimentPresetsTest, "LatencyCombat.UI.ExperimentPresetsData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatExperimentPresetsTest::RunTest(const FString& Parameters)
{
	const UCombatExperimentPresetsDataAsset* Presets = UCombatExperimentPresetsDataAsset::Resolve(nullptr);
	for (const int32 Lag : Presets->LagPresetsMs)
	{
		TestTrue(FString::Printf(TEXT("Default preset %dms is accepted by the server"), Lag),
			FCombatExperimentState::IsValidLag(Lag));
	}
	TestEqual(TEXT("0 -> 50"), Presets->GetNextLagPreset(0), 50);
	TestEqual(TEXT("200 -> 500"), Presets->GetNextLagPreset(200), 500);
	TestEqual(TEXT("Custom 250 -> 500"), Presets->GetNextLagPreset(250), 500);
	TestEqual(TEXT("500 wraps to 0"), Presets->GetNextLagPreset(500), 0);
	TestEqual(TEXT("Custom 550 wraps to 0"), Presets->GetNextLagPreset(550), 0);
	TestTrue(TEXT("Baseline preset is valid"), Presets->BaselinePreset.IsValid());
	TestTrue(TEXT("Comparison preset is valid"), Presets->ComparisonPreset.IsValid());
	return true;
}
#endif
