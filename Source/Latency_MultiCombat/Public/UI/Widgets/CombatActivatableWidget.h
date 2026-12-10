#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CombatActivatableWidget.generated.h"

UENUM(BlueprintType)
enum class ECombatWidgetInputMode : uint8
{
	// 게임 입력만(HUD처럼 보기만 하는 위젯).
	Game,
	// UI 입력만, 커서 표시, 이동·시점 입력 무시.
	Menu,
	// UI와 게임 모두 입력을 받는다.
	GameAndMenu
};

// 활성화되면 입력 모드를 선언하는 위젯 베이스. PlayerController에서 SetInputMode를 직접 호출하지 않는다.
// 입력 모드는 WBP의 Class Defaults에서 고른다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatActivatableWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	// 활성화될 때 게임패드/키보드 포커스를 받을 위젯(보통 첫 버튼). WBP에서 이 이름으로 둔다.
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DefaultFocusWidget;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	ECombatWidgetInputMode InputMode = ECombatWidgetInputMode::Game;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	EMouseCaptureMode GameMouseCaptureMode = EMouseCaptureMode::CapturePermanently;
};
