#include "CombatFrontEndGameMode.h"
#include "CommonActivatableWidget.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/CombatUISettings.h"
#include "UI/Widgets/CombatActivatableWidget.h"

ACombatFrontEndGameMode::ACombatFrontEndGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = ACombatFrontEndHUD::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
	GameStateClass = AGameStateBase::StaticClass();
}

void ACombatFrontEndHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		// PlayerController::MyHUD가 정해진 다음 프레임에 올린다(ACombatHUD와 같은 순서).
		GetWorldTimerManager().SetTimerForNextTick(this, &ACombatFrontEndHUD::ShowMainMenu);
	}
}

void ACombatFrontEndHUD::ShowMainMenu()
{
	UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(this);
	const TSoftClassPtr<UCombatActivatableWidget>& MenuClass = GetDefault<UCombatUISettings>()->MainMenuClass;
	if (!UI || !PlayerOwner)
	{
		return;
	}
	if (MenuClass.IsNull())
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatUI] Project Settings > Combat UI > Main Menu Class가 비어 있습니다."));
		return;
	}
	UI->PushStreamedContentToLayer(
		PlayerOwner, ECombatUILayer::Menu, TSoftClassPtr<UCommonActivatableWidget>(MenuClass.ToSoftObjectPath()));
}
