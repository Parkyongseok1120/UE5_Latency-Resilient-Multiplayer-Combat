#pragma once

#include "CoreMinimal.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "Types/SlateEnums.h"
#include "CombatMenuScreenWidgets.generated.h"

class UCombatMenuViewModel;
class UEditableTextBox;

// 프런트엔드의 메인 메뉴(Menu 레이어, 스택 맨 아래). 버튼은 WBP에서 Combat Menu Viewmodel 명령에 MVVM으로 연결한다.
// 서버 주소 입력 칸만 여기서 VM과 잇는다. 글자를 칠 때마다 VM 값을 다시 칸에 쓰면 커서가 튀기 때문이다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatMainMenuWidget : public UCombatActivatableWidget
{
	GENERATED_BODY()

public:
	UCombatMainMenuWidget();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	// 메인 메뉴는 닫을 수 없으므로 뒤로 키는 종료 확인으로 쓴다.
	virtual bool NativeOnHandleBackAction() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> Input_Address;

private:
	UCombatMenuViewModel* GetMenuViewModel() const;
	UFUNCTION()
	void HandleAddressChanged(const FText& Text);
	UFUNCTION()
	void HandleAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod);
};

// 매치 중 Esc로 여는 게임 메뉴(Menu 레이어). 커서를 보이고 이동·시점 입력을 막으며, 뒤로 키로 닫힌다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatGameMenuWidget : public UCombatActivatableWidget
{
	GENERATED_BODY()

public:
	UCombatGameMenuWidget();
};
