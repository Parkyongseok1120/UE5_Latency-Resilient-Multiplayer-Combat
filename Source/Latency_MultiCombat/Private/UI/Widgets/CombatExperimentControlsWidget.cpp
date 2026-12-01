#include "UI/Widgets/CombatExperimentControlsWidget.h"
#include "CombatPlayerController.h"

UCombatExperimentControlsWidget::UCombatExperimentControlsWidget()
{
	InputMode = ECombatWidgetInputMode::Menu;
	bIsBackHandler = true;
	CloseKeys = {EKeys::One, EKeys::Tab};
}

void UCombatExperimentControlsWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (ACombatPlayerController* PC = Cast<ACombatPlayerController>(GetOwningPlayer()))
	{
		PC->HandleExperimentControlsActivated(true);
	}
}

void UCombatExperimentControlsWidget::NativeOnDeactivated()
{
	if (ACombatPlayerController* PC = Cast<ACombatPlayerController>(GetOwningPlayer()))
	{
		PC->HandleExperimentControlsActivated(false);
	}
	Super::NativeOnDeactivated();
}

bool UCombatExperimentControlsWidget::NativeOnHandleBackAction()
{
	DeactivateWidget();
	return true;
}

UWidget* UCombatExperimentControlsWidget::NativeGetDesiredFocusTarget() const
{
	return DefaultFocusWidget ? DefaultFocusWidget.Get() : Super::NativeGetDesiredFocusTarget();
}

FReply UCombatExperimentControlsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CloseKeys.Contains(InKeyEvent.GetKey()))
	{
		DeactivateWidget();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
