#include "UI/Widgets/CombatMenuScreenWidgets.h"
#include "Components/EditableTextBox.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/ViewModels/CombatMenuViewModel.h"

UCombatMainMenuWidget::UCombatMainMenuWidget()
{
	InputMode = ECombatWidgetInputMode::Menu;
	bIsBackHandler = true;
}

UCombatMenuViewModel* UCombatMainMenuWidget::GetMenuViewModel() const
{
	return Cast<UCombatMenuViewModel>(
		UCombatUIManagerSubsystem::FindViewModelForPlayer(GetOwningPlayer(), UCombatMenuViewModel::StaticClass()));
}

void UCombatMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Input_Address)
	{
		Input_Address->OnTextChanged.AddUniqueDynamic(this, &UCombatMainMenuWidget::HandleAddressChanged);
		Input_Address->OnTextCommitted.AddUniqueDynamic(this, &UCombatMainMenuWidget::HandleAddressCommitted);
	}
}

void UCombatMainMenuWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (const UCombatMenuViewModel* Menu = GetMenuViewModel(); Menu && Input_Address)
	{
		Input_Address->SetText(Menu->GetServerAddressText());
	}
}

bool UCombatMainMenuWidget::NativeOnHandleBackAction()
{
	if (UCombatMenuViewModel* Menu = GetMenuViewModel())
	{
		Menu->RequestQuit();
	}
	return true;
}

void UCombatMainMenuWidget::HandleAddressChanged(const FText& Text)
{
	if (UCombatMenuViewModel* Menu = GetMenuViewModel())
	{
		Menu->SetServerAddress(Text);
	}
}

void UCombatMainMenuWidget::HandleAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	UCombatMenuViewModel* Menu = GetMenuViewModel();
	if (Menu && CommitMethod == ETextCommit::OnEnter)
	{
		Menu->SetServerAddress(Text);
		Menu->JoinGame();
	}
}

UCombatGameMenuWidget::UCombatGameMenuWidget()
{
	InputMode = ECombatWidgetInputMode::Menu;
	bIsBackHandler = true;
}
