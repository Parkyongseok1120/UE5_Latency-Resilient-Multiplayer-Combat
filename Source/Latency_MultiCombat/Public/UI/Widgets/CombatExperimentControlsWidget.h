#pragma once

#include "CoreMinimal.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "InputCoreTypes.h"
#include "CombatExperimentControlsWidget.generated.h"

// 실험 조작 패널(Menu 레이어). 버튼 배치·스타일·View Binding은 WBP에서 하고,
// 여기서는 닫기 입력과 활성 상태를 PlayerController에 알리는 일만 한다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatExperimentControlsWidget : public UCombatActivatableWidget
{
	GENERATED_BODY()

public:
	UCombatExperimentControlsWidget();

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// 패널이 Menu 입력을 가져간 동안에도 닫을 수 있는 키(기본: 1, Tab). Class Defaults에서 바꾼다.
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> CloseKeys;

	// 열렸을 때 게임패드/키보드 포커스를 받을 위젯(보통 첫 버튼).
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DefaultFocusWidget;
};
