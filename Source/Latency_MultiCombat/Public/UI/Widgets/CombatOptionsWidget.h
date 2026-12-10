#pragma once

#include "CoreMinimal.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "CombatOptionsWidget.generated.h"

class UCombatMenuViewModel;
class UCommonButtonBase;
class USlider;

// 설정 화면(Modal 레이어, 연 메뉴는 아래에 켜진 채로 남는다). 메인 메뉴와 게임 메뉴의 "설정" 버튼이 열고,
// 뒤로 키·뒤로 버튼으로 닫힌다.
// 바꾼 값은 바로 적용되고, 슬라이더를 놓을 때와 화면이 닫힐 때 GameUserSettings.ini에 저장된다.
// 값 글자는 WBP에서 Combat Menu Viewmodel에 MVVM으로 묶는다. 슬라이더만 여기서 VM과 잇는다.
// 끄는 동안 VM 값을 다시 슬라이더에 쓰면 손잡이가 튀기 때문이다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatOptionsWidget : public UCombatActivatableWidget
{
	GENERATED_BODY()

public:
	UCombatOptionsWidget();

	USlider* GetMouseSensitivitySlider() const { return Slider_MouseSensitivity; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<USlider> Slider_MouseSensitivity;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> Btn_Back;

private:
	UCombatMenuViewModel* GetMenuViewModel() const;
	UFUNCTION()
	void HandleMouseSensitivityChanged(float Value);
	UFUNCTION()
	void HandleSliderReleased();
	void HandleBackClicked();
};
