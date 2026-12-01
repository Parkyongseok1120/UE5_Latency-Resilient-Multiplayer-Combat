#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "CombatListEntryWidget.generated.h"

// ListView/TileView 엔트리 베이스. 리스트 아이템(ViewModel)을 이 위젯의 MVVM View에 그대로 넣는다.
// WBP에서는 아이템과 같은 클래스의 Viewmodel을 Creation Type = Manual로 선언하고 View Binding만 한다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatListEntryWidget : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()

protected:
	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
};
