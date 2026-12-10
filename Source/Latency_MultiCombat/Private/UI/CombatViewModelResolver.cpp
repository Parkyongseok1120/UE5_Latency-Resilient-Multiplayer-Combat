#include "UI/CombatViewModelResolver.h"
#include "Blueprint/UserWidget.h"
#include "CombatHUD.h"
#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatMenuViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "UI/ViewModels/CombatTelemetryViewModel.h"

UObject* UCombatViewModelResolver::CreateInstance(
	const UClass* ExpectedType, const UUserWidget* UserWidget, const UMVVMView* View) const
{
	return UserWidget ? ACombatHUD::FindViewModelForPlayer(UserWidget->GetOwningPlayer(), ExpectedType) : nullptr;
}

#if WITH_EDITOR
bool UCombatViewModelResolver::DoesSupportViewModelClass(const UClass* Class) const
{
	return Class && (Class->IsChildOf<UCombatPlayerViewModel>() || Class->IsChildOf<UCombatMatchViewModel>() ||
		Class->IsChildOf<UCombatExperimentViewModel>() || Class->IsChildOf<UCombatTelemetryViewModel>() ||
		Class->IsChildOf<UCombatMenuViewModel>());
}
#endif
