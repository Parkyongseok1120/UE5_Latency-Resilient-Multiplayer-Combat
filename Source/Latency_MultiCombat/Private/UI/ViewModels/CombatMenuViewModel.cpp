#include "UI/ViewModels/CombatMenuViewModel.h"
#include "CombatHUD.h"
#include "CombatSessionSubsystem.h"
#include "CombatUserSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/CombatUISettings.h"
#include "UI/Widgets/CombatActivatableWidget.h"

#define LOCTEXT_NAMESPACE "CombatMenu"

void UCombatMenuViewModel::Initialize(ULocalPlayer* InLocalPlayer, UCombatSessionSubsystem* Session)
{
	LocalPlayer = InLocalPlayer;
	UE_MVVM_SET_PROPERTY_VALUE(ServerAddress, FText::FromString(GetDefault<UCombatSessionSettings>()->DefaultJoinAddress));
	UpdateCanJoin();
	RefreshOptions();
	if (Session)
	{
		Session->OnFailure.AddWeakLambda(this, [this](const FText& Reason)
		{
			SetBusy(false);
			SetStatus(Reason);
		});
		SetStatus(Session->GetLastFailure());
	}
}

void UCombatMenuViewModel::HandleWorldChanged()
{
	SetBusy(false);
}

APlayerController* UCombatMenuViewModel::GetPlayerController() const
{
	return LocalPlayer.IsValid() ? LocalPlayer->PlayerController.Get() : nullptr;
}

void UCombatMenuViewModel::SetStatus(const FText& InStatus)
{
	UE_MVVM_SET_PROPERTY_VALUE(StatusText, InStatus);
}

void UCombatMenuViewModel::SetBusy(bool bInBusy)
{
	UE_MVVM_SET_PROPERTY_VALUE(bBusy, bInBusy);
	UE_MVVM_SET_PROPERTY_VALUE(bCanHost, !bInBusy);
	UpdateCanJoin();
}

void UCombatMenuViewModel::UpdateCanJoin()
{
	FString Normalized;
	UE_MVVM_SET_PROPERTY_VALUE(
		bCanJoin, !bBusy && UCombatSessionSubsystem::NormalizeAddress(ServerAddress.ToString(), Normalized));
}

void UCombatMenuViewModel::SetServerAddress(const FText& InAddress)
{
	UE_MVVM_SET_PROPERTY_VALUE(ServerAddress, InAddress);
	UpdateCanJoin();
}

void UCombatMenuViewModel::HostGame()
{
	APlayerController* PC = GetPlayerController();
	UCombatSessionSubsystem* Session = PC ? PC->GetGameInstance()->GetSubsystem<UCombatSessionSubsystem>() : nullptr;
	if (!Session || bBusy)
	{
		return;
	}
	SetStatus(LOCTEXT("Hosting", "전투 맵을 여는 중..."));
	SetBusy(true);
	if (!Session->HostGame(PC))
	{
		SetBusy(false);
	}
}

void UCombatMenuViewModel::JoinGame()
{
	APlayerController* PC = GetPlayerController();
	UCombatSessionSubsystem* Session = PC ? PC->GetGameInstance()->GetSubsystem<UCombatSessionSubsystem>() : nullptr;
	if (!Session || bBusy)
	{
		return;
	}
	FString Address;
	if (!UCombatSessionSubsystem::NormalizeAddress(ServerAddress.ToString(), Address))
	{
		SetStatus(LOCTEXT("BadAddress", "주소는 host 또는 host:port 형식으로 입력하세요."));
		return;
	}
	SetStatus(FText::Format(LOCTEXT("Joining", "{0}에 접속하는 중..."), FText::FromString(Address)));
	SetBusy(true);
	if (!Session->JoinGame(PC, Address))
	{
		SetBusy(false);
	}
}

void UCombatMenuViewModel::ResumeGame()
{
	if (ACombatHUD* HUD = GetPlayerController() ? Cast<ACombatHUD>(GetPlayerController()->GetHUD()) : nullptr)
	{
		HUD->SetGameMenuOpen(false);
	}
}

void UCombatMenuViewModel::RequestReturnToMainMenu()
{
	APlayerController* PC = GetPlayerController();
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
	if (!UI || bBusy)
	{
		return;
	}
	const bool bHost = PC->GetNetMode() == NM_ListenServer;
	const FText Body = bHost ? LOCTEXT("LeaveHostBody", "매치를 끝내고 메인 메뉴로 돌아갑니다. 접속한 플레이어도 모두 나가게 됩니다.")
							 : LOCTEXT("LeaveBody", "매치에서 나가 메인 메뉴로 돌아갑니다.");
	UI->ShowConfirmation(PC, LOCTEXT("LeaveTitle", "메인 메뉴로"), Body, LOCTEXT("LeaveConfirm", "나가기"),
		FCombatDialogResult::CreateWeakLambda(this, [this](bool bConfirmed)
		{
			APlayerController* Player = GetPlayerController();
			if (!bConfirmed || !Player)
			{
				return;
			}
			SetBusy(true);
			SetStatus(FText::GetEmpty());
			Player->GetGameInstance()->GetSubsystem<UCombatSessionSubsystem>()->ReturnToMainMenu(Player);
		}));
}

void UCombatMenuViewModel::RequestQuit()
{
	APlayerController* PC = GetPlayerController();
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
	if (!UI)
	{
		return;
	}
	UI->ShowConfirmation(PC, LOCTEXT("QuitTitle", "게임 종료"), LOCTEXT("QuitBody", "게임을 종료할까요?"),
		LOCTEXT("QuitConfirm", "종료"), FCombatDialogResult::CreateWeakLambda(this, [this](bool bConfirmed)
		{
			APlayerController* Player = GetPlayerController();
			if (bConfirmed && Player)
			{
				Player->GetGameInstance()->GetSubsystem<UCombatSessionSubsystem>()->QuitGame(Player);
			}
		}));
}

void UCombatMenuViewModel::OpenOptions()
{
	RefreshOptions();
	APlayerController* PC = GetPlayerController();
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
	const TSoftClassPtr<UCombatActivatableWidget>& OptionsClass = GetDefault<UCombatUISettings>()->OptionsClass;
	if (!UI || OptionsClass.IsNull() || bBusy)
	{
		return;
	}
	// Menu 스택에 쌓으면 아래 메뉴가 먼저 꺼지고 전환이 끝난 뒤에야 설정 화면이 켜져서, 그 사이 잠깐
	// Game 입력 모드(커서 숨김, 시점·사격 입력 허용)가 된다. Modal 레이어에 올려 아래 메뉴를 켜 둔다.
	UI->PushStreamedContentToLayer(PC, ECombatUILayer::Modal, OptionsClass);
}

void UCombatMenuViewModel::SetMouseSensitivity(float InSensitivity)
{
	UCombatUserSettings& Settings = UCombatUserSettings::Get();
	Settings.SetMouseSensitivity(InSensitivity);
	ShowMouseSensitivity(Settings.GetMouseSensitivity());
}

void UCombatMenuViewModel::SaveOptions()
{
	UCombatUserSettings::Get().SaveSettings();
}

void UCombatMenuViewModel::RefreshOptions()
{
	ShowMouseSensitivity(UCombatUserSettings::Get().GetMouseSensitivity());
}

void UCombatMenuViewModel::ShowMouseSensitivity(float InSensitivity)
{
	// 새로 만든 FText는 같은 글자여도 다른 값으로 보고 알림을 보내므로, 값이 그대로면 여기서 멈춘다.
	if (InSensitivity == MouseSensitivity && !MouseSensitivityText.IsEmpty())
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(MouseSensitivity, InSensitivity);
	UE_MVVM_SET_PROPERTY_VALUE(MouseSensitivityText, FText::AsNumber(InSensitivity, &FNumberFormattingOptions()
		.SetMinimumFractionalDigits(2).SetMaximumFractionalDigits(2).SetUseGrouping(false)));
}

#undef LOCTEXT_NAMESPACE
