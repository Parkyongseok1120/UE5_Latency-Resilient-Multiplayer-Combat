#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CombatUserSettings.generated.h"

// 이 컴퓨터 사용자의 조작 설정. 서버로 보내지 않고 Saved/Config/<플랫폼>/GameUserSettings.ini에 남긴다.
// 설정 화면(UCombatMenuViewModel)이 바꾸고 저장하며, 시점 입력(UCombatInputComponent::Look)이 읽는다.
// 클래스 기본 객체 하나를 설정 저장소로 쓴다(Get).
UCLASS(Config = GameUserSettings)
class LATENCY_MULTICOMBAT_API UCombatUserSettings : public UObject
{
	GENERATED_BODY()

public:
	static constexpr float MinMouseSensitivity = 0.1f;
	// 감도 1에서 마우스 1카운트 = 0.07도. 범위는 Lyra의 마우스 감도 설정과 같게 0~10으로 둔다.
	static constexpr float MaxMouseSensitivity = 10.f;
	static constexpr float DefaultMouseSensitivity = 1.f;
	// 설정 화면 슬라이더의 키보드·마우스 한 칸.
	static constexpr float MouseSensitivityStep = 0.05f;

	static UCombatUserSettings& Get();

	// 마우스 시점 회전 배율(1 = 기본 속도). ini를 직접 고쳐 범위를 벗어난 값도 범위 안으로 돌려준다.
	float GetMouseSensitivity() const;
	// 범위로 자르고 0.01 단위로 맞춘다. 파일에는 SaveSettings를 불러야 쓴다.
	void SetMouseSensitivity(float InSensitivity);
	void SaveSettings();

	static float SanitizeMouseSensitivity(float InSensitivity);

private:
	UPROPERTY(Config)
	float MouseSensitivity = DefaultMouseSensitivity;
};
