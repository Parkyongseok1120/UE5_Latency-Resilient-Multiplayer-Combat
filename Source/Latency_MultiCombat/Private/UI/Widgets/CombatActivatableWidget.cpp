#include "UI/Widgets/CombatActivatableWidget.h"
#include "Input/UIActionBindingHandle.h"

UWidget* UCombatActivatableWidget::NativeGetDesiredFocusTarget() const
{
	return DefaultFocusWidget ? DefaultFocusWidget.Get() : Super::NativeGetDesiredFocusTarget();
}

TOptional<FUIInputConfig> UCombatActivatableWidget::GetDesiredInputConfig() const
{
	switch (InputMode)
	{
		case ECombatWidgetInputMode::Menu:
		{
			FUIInputConfig Config(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
			Config.bIgnoreMoveInput = true;
			Config.bIgnoreLookInput = true;
			return Config;
		}
		case ECombatWidgetInputMode::GameAndMenu:
			return FUIInputConfig(ECommonInputMode::All, GameMouseCaptureMode, false);
		case ECombatWidgetInputMode::Game:
		default:
			return FUIInputConfig(ECommonInputMode::Game, GameMouseCaptureMode);
	}
}
