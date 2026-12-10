#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CombatFrontEndSetupCommandlet.generated.h"

// 프런트엔드 맵 /Game/Level/L_FrontEnd를 만든다.
// 하늘·조명, 바닥, 메뉴 배경 캐릭터(ACombatMenuCharacter, Aemeath), Player 0 자동 카메라,
// World Settings > GameMode Override = ACombatFrontEndGameMode.
// 맵이 이미 있으면 건드리지 않는다(에디터에서 다듬은 배경을 덮어쓰지 않기 위해서다). 새로 만들려면 -Rebuild.
//
// 실행: UnrealEditor-Cmd.exe Latency_MultiCombat.uproject -run=CombatFrontEndSetup -unattended -nullrhi [-Rebuild]
UCLASS()
class UCombatFrontEndSetupCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UCombatFrontEndSetupCommandlet();

	virtual int32 Main(const FString& Params) override;
};
