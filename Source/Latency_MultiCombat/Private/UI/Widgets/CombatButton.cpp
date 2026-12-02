#include "UI/Widgets/CombatButton.h"
#include "CommonTextBlock.h"

void UCombatButton::SetButtonText(const FText& InText)
{
	ButtonText = InText;
	if (Text_Label)
	{
		Text_Label->SetText(ButtonText);
	}
}

void UCombatButton::NativePreConstruct()
{
	Super::NativePreConstruct();
	SetButtonText(ButtonText);
}
