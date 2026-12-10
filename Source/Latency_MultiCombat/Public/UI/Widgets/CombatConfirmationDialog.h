#pragma once

#include "CoreMinimal.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "CombatConfirmationDialog.generated.h"

class UCombatButton;
class UCommonTextBlock;

// 확인 창 결과. true = 확인, false = 취소(뒤로 키 포함).
DECLARE_DELEGATE_OneParam(FCombatDialogResult, bool /*bConfirmed*/);

// Modal 레이어에 올라가는 확인 창(Lyra의 CommonGameDialog 역할). 내용은 띄울 때마다 달라서
// ViewModel 대신 SetupDialog로 받는다. 배치·스타일은 WBP_ConfirmationDialog가 정한다.
UCLASS(Abstract, Blueprintable)
class LATENCY_MULTICOMBAT_API UCombatConfirmationDialog : public UCombatActivatableWidget
{
	GENERATED_BODY()

public:
	UCombatConfirmationDialog();

	void SetupDialog(const FText& Title, const FText& Body, const FText& ConfirmLabel, FCombatDialogResult InOnResult);

	UFUNCTION(BlueprintCallable, Category = "Dialog")
	void Confirm() { Close(true); }

	UFUNCTION(BlueprintCallable, Category = "Dialog")
	void Cancel() { Close(false); }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> Text_Body;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCombatButton> Btn_Confirm;

	// 실수로 확인하지 않도록 기본 포커스는 취소 버튼이다.
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCombatButton> Btn_Cancel;

private:
	void Close(bool bConfirmed);

	FCombatDialogResult OnResult;
};
