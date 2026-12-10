#include "UI/Widgets/CombatOptionsWidget.h"
#include "CombatUserSettings.h"
#include "CommonButtonBase.h"
#include "Components/Slider.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/ViewModels/CombatMenuViewModel.h"

UCombatOptionsWidget::UCombatOptionsWidget()
{
	InputMode = ECombatWidgetInputMode::Menu;
	bIsBackHandler = true;
}

UCombatMenuViewModel* UCombatOptionsWidget::GetMenuViewModel() const
{
	return Cast<UCombatMenuViewModel>(
		UCombatUIManagerSubsystem::FindViewModelForPlayer(GetOwningPlayer(), UCombatMenuViewModel::StaticClass()));
}

void UCombatOptionsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Slider_MouseSensitivity)
	{
		// 범위와 한 칸은 설정 코드가 정한다(WBP 값과 어긋나지 않게).
		Slider_MouseSensitivity->SetMinValue(UCombatUserSettings::MinMouseSensitivity);
		Slider_MouseSensitivity->SetMaxValue(UCombatUserSettings::MaxMouseSensitivity);
		Slider_MouseSensitivity->SetStepSize(UCombatUserSettings::MouseSensitivityStep);
		Slider_MouseSensitivity->OnValueChanged.AddUniqueDynamic(this, &UCombatOptionsWidget::HandleMouseSensitivityChanged);
		Slider_MouseSensitivity->OnMouseCaptureEnd.AddUniqueDynamic(this, &UCombatOptionsWidget::HandleSliderReleased);
		Slider_MouseSensitivity->OnControllerCaptureEnd.AddUniqueDynamic(this, &UCombatOptionsWidget::HandleSliderReleased);
	}
	if (Btn_Back)
	{
		Btn_Back->OnClicked().AddUObject(this, &UCombatOptionsWidget::HandleBackClicked);
	}
}

void UCombatOptionsWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	UCombatMenuViewModel* Menu = GetMenuViewModel();
	if (Menu)
	{
		Menu->RefreshOptions();
	}
	if (Slider_MouseSensitivity)
	{
		Slider_MouseSensitivity->SetValue(
			Menu ? Menu->GetMouseSensitivity() : UCombatUserSettings::Get().GetMouseSensitivity());
	}
}

void UCombatOptionsWidget::NativeOnDeactivated()
{
	if (UCombatMenuViewModel* Menu = GetMenuViewModel())
	{
		Menu->SaveOptions();
	}
	Super::NativeOnDeactivated();
}

UWidget* UCombatOptionsWidget::NativeGetDesiredFocusTarget() const
{
	return Slider_MouseSensitivity ? Slider_MouseSensitivity.Get() : Super::NativeGetDesiredFocusTarget();
}

void UCombatOptionsWidget::HandleMouseSensitivityChanged(float Value)
{
	if (UCombatMenuViewModel* Menu = GetMenuViewModel())
	{
		Menu->SetMouseSensitivity(Value);
	}
}

void UCombatOptionsWidget::HandleSliderReleased()
{
	if (UCombatMenuViewModel* Menu = GetMenuViewModel())
	{
		Menu->SaveOptions();
	}
}

void UCombatOptionsWidget::HandleBackClicked()
{
	DeactivateWidget();
}
