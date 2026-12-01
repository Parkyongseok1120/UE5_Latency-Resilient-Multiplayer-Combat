#include "UI/Widgets/CombatRootLayout.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

UCommonActivatableWidgetStack* UCombatRootLayout::GetLayerStack(ECombatUILayer Layer) const
{
	switch (Layer)
	{
		case ECombatUILayer::Menu:
			return MenuLayer;
		case ECombatUILayer::Modal:
			return ModalLayer ? ModalLayer.Get() : MenuLayer.Get();
		case ECombatUILayer::Game:
		default:
			return GameLayer;
	}
}

UCommonActivatableWidget* UCombatRootLayout::PushToLayer(
	ECombatUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass)
{
	UCommonActivatableWidgetStack* Stack = GetLayerStack(Layer);
	return Stack && WidgetClass ? Stack->AddWidget<UCommonActivatableWidget>(WidgetClass) : nullptr;
}
