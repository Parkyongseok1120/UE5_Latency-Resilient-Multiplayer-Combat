#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CombatUIScaffoldCommandlet.generated.h"

// 전투 UI의 첫 버전 에셋(폰트, Common UI 스타일, 입력 데이터, WBP와 MVVM View Binding)을 만든다.
// 이미 있는 에셋은 열어서 재사용만 하고 고치지 않는다. 디자이너가 다듬은 WBP를 덮어쓰지 않기 위해서다.
// 다시 만들고 싶은 WBP는 에디터에서 지운 뒤 실행한다.
//
// 실행: UnrealEditor-Cmd.exe Latency_MultiCombat.uproject -run=CombatUIScaffold -unattended -nullrhi
UCLASS()
class UCombatUIScaffoldCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UCombatUIScaffoldCommandlet();

	virtual int32 Main(const FString& Params) override;
};
