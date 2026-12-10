#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "CombatFrontEndGameMode.generated.h"

// 프런트엔드 맵(L_FrontEnd)의 게임 모드. 폰 없이 배경 카메라(Auto Activate for Player 0)만 보여 주고,
// 메인 메뉴는 ACombatFrontEndHUD가 올린다. 맵의 World Settings > GameMode Override로 지정한다.
UCLASS()
class LATENCY_MULTICOMBAT_API ACombatFrontEndGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACombatFrontEndGameMode();

protected:
	// 메뉴 맵에서는 플레이어를 스폰하지 않는다(HUD 초기화는 PostLogin에서 이미 끝났다).
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
};

// 프런트엔드의 UI 진입점. Project Settings > Combat UI > Main Menu Class를 Menu 레이어에 올린다.
// (Lyra에서 FrontendStateComponent가 하는 일. 이 프로젝트는 레이어에 화면을 올리는 일을 HUD가 맡는다.)
UCLASS()
class LATENCY_MULTICOMBAT_API ACombatFrontEndHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

private:
	void ShowMainMenu();
};
