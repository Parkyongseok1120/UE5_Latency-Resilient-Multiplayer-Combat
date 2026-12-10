#include "UI/Widgets/CombatConfirmationDialog.h"
#include "CommonTextBlock.h"
#include "UI/Widgets/CombatButton.h"

UCombatConfirmationDialog::UCombatConfirmationDialog()
{
	InputMode = ECombatWidgetInputMode::Menu;
	bIsBackHandler = true;
	bIsModal = true;
}

void UCombatConfirmationDialog::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Btn_Confirm)
	{
		Btn_Confirm->OnClicked().AddUObject(this, &UCombatConfirmationDialog::Confirm);
	}
	if (Btn_Cancel)
	{
		Btn_Cancel->OnClicked().AddUObject(this, &UCombatConfirmationDialog::Cancel);
	}
}

void UCombatConfirmationDialog::SetupDialog(
	const FText& Title, const FText& Body, const FText& ConfirmLabel, FCombatDialogResult InOnResult)
{
	OnResult = MoveTemp(InOnResult);
	if (Text_Title)
	{
		Text_Title->SetText(Title);
	}
	if (Text_Body)
	{
		Text_Body->SetText(Body);
	}
	if (Btn_Confirm && !ConfirmLabel.IsEmpty())
	{
		Btn_Confirm->SetButtonText(ConfirmLabel);
	}
}

void UCombatConfirmationDialog::NativeOnDeactivated()
{
	// 결과 없이 닫힌 경우(레이어 정리 등)는 취소로 본다.
	if (OnResult.IsBound())
	{
		FCombatDialogResult Pending = MoveTemp(OnResult);
		OnResult.Unbind();
		Pending.Execute(false);
	}
	Super::NativeOnDeactivated();
}

bool UCombatConfirmationDialog::NativeOnHandleBackAction()
{
	Cancel();
	return true;
}

UWidget* UCombatConfirmationDialog::NativeGetDesiredFocusTarget() const
{
	return Btn_Cancel ? Btn_Cancel.Get() : Super::NativeGetDesiredFocusTarget();
}

void UCombatConfirmationDialog::Close(bool bConfirmed)
{
	// 결과 처리(맵 이동·종료)가 이 창을 정리할 수 있으므로 먼저 닫고 나서 알린다.
	FCombatDialogResult Pending = MoveTemp(OnResult);
	OnResult.Unbind();
	if (IsActivated())
	{
		DeactivateWidget();
	}
	Pending.ExecuteIfBound(bConfirmed);
}
