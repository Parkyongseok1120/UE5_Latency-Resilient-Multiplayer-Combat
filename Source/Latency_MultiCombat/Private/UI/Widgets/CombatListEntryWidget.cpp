#include "UI/Widgets/CombatListEntryWidget.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"

void UCombatListEntryWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	if (View && ListItemObject && ListItemObject->Implements<UNotifyFieldValueChanged>())
	{
		View->SetViewModelByClass(TScriptInterface<INotifyFieldValueChanged>(ListItemObject));
	}
}
