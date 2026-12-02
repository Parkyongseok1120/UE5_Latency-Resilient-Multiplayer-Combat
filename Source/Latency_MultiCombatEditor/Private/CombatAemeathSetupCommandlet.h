#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CombatAemeathSetupCommandlet.generated.h"

// 에이메스를 플레이어 캐릭터로 쓰는 데 필요한 에셋을 만든다.
//  - Aemeath_Skeleton의 HandGrip_R 소켓 (원본 무기 위치 본 WeaponProp01/02와 마네킹 그립 기준으로 계산)
//  - 에이메스 라이플 Idle/Walk/Run 8방향 블렌드스페이스
//  - UCombatAnimInstance를 부모로 한 AnimBP (블렌드스페이스 → DefaultSlot → 출력, Biped 본 이름의 조준/왼손 IK)
//  - DA_DefaultCharacter를 복제한 DA_Character_Aemeath (MeshScale은 정수리가 캡슐 꼭대기에 닿게 계산)
//  - 사망 래그돌용 PA_Aemeath (몸통·팔다리 Biped 본만), 메시에 지정
// 이미 있는 에셋과 소켓은 고치지 않는다. 다시 만들려면 지운 뒤 실행한다.
//
// 실행: UnrealEditor-Cmd.exe Latency_MultiCombat.uproject -run=CombatAemeathSetup -unattended -nullrhi
UCLASS()
class UCombatAemeathSetupCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UCombatAemeathSetupCommandlet();

	virtual int32 Main(const FString& Params) override;
};
