#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "CombatRootLayout.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;

UENUM(BlueprintType)
enum class ECombatUILayer : uint8
{
	Game,
	Menu,
	Modal
};

// 로컬 플레이어당 하나인 UI 루트. 레이어 배치·순서는 WBP에서 정하고, C++는 "이 이름의 스택이 있어야 한다"는 계약만 둔다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatRootLayout : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Layout")
	UCommonActivatableWidget* PushToLayer(ECombatUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	UFUNCTION(BlueprintPure, Category = "Layout")
	UCommonActivatableWidgetStack* GetLayerStack(ECombatUILayer Layer) const;

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> GameLayer;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> MenuLayer;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonActivatableWidgetStack> ModalLayer;
};
