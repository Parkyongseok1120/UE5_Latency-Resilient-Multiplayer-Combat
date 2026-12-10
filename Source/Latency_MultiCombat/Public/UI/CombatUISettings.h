#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CombatUISettings.generated.h"

class UCombatRootLayout;
class UCombatActivatableWidget;
class UCombatConfirmationDialog;
class UCombatExperimentPresetsDataAsset;

// Project Settings > Game > Combat UI. 어떤 WBP를 띄울지는 코드가 아니라 여기서 에디터로 지정한다.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Combat UI"))
class LATENCY_MULTICOMBAT_API UCombatUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Game/Menu/Modal 레이어 스택을 가진 루트 레이아웃 WBP.
	UPROPERTY(Config, EditAnywhere, Category = "Widgets")
	TSoftClassPtr<UCombatRootLayout> RootLayoutClass;

	// Game 레이어에 올라가는 전투 HUD WBP(체력·탄약·점수·로스터·텔레메트리 표시).
	UPROPERTY(Config, EditAnywhere, Category = "Widgets")
	TSoftClassPtr<UCombatActivatableWidget> GameHUDClass;

	// Menu 레이어에 올라가는 실험 조작 패널 WBP(1 키). 입력 모드는 위젯이 선언한다.
	UPROPERTY(Config, EditAnywhere, Category = "Widgets")
	TSoftClassPtr<UCombatActivatableWidget> ExperimentControlsClass;

	// Menu 레이어에 올라가는 게임 메뉴 WBP(Esc). 계속하기·메인 메뉴로·종료.
	UPROPERTY(Config, EditAnywhere, Category = "Widgets")
	TSoftClassPtr<UCombatActivatableWidget> GameMenuClass;

	// 프런트엔드 맵(L_FrontEnd)에서 Menu 레이어에 올라가는 메인 메뉴 WBP.
	UPROPERTY(Config, EditAnywhere, Category = "Widgets|Front End")
	TSoftClassPtr<UCombatActivatableWidget> MainMenuClass;

	// 메인 메뉴·게임 메뉴의 "설정" 버튼으로 Modal 레이어에 올라가는 설정 화면 WBP(마우스 감도).
	UPROPERTY(Config, EditAnywhere, Category = "Widgets")
	TSoftClassPtr<UCombatActivatableWidget> OptionsClass;

	// Modal 레이어에 올라가는 확인 창 WBP. 비워 두면 확인이 필요한 명령(종료·나가기)은 실행되지 않는다.
	UPROPERTY(Config, EditAnywhere, Category = "Widgets|Dialogs")
	TSoftClassPtr<UCombatConfirmationDialog> ConfirmationDialogClass;

	// 비워 두면 C++ 기본값(0/50/100/150/200/500ms)을 쓴다.
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UCombatExperimentPresetsDataAsset> ExperimentPresets;

	// 텔레메트리·시나리오 진행처럼 매 프레임 변하는 측정값을 ViewModel에 반영하는 주기(초).
	UPROPERTY(Config, EditAnywhere, Category = "Refresh", meta = (ClampMin = "0.02", ClampMax = "1.0"))
	float TelemetryRefreshInterval = 0.1f;
};
