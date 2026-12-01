#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/CombatExperimentState.h"
#include "CombatExperimentPresetsDataAsset.generated.h"

// 실험 패널·단축키·시나리오 프리셋의 단일 원천. 서버 검증 규칙(FCombatExperimentState::IsValidLag)은 별도로 유지한다.
UCLASS(BlueprintType)
class LATENCY_MULTICOMBAT_API UCombatExperimentPresetsDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UCombatExperimentPresetsDataAsset();

	// 편도 지연 프리셋(ms). 버튼 목록과 F7 순환 순서로 쓰인다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag")
	TArray<int32> LagPresetsMs;

	// -/+ 버튼 한 번의 지연 변화량(ms).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lag", meta = (ClampMin = "50"))
	int32 LagStepMs = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FCombatScenarioSettings BaselinePreset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FCombatScenarioSettings ComparisonPreset;

	// 에셋 미지정 시 CDO 기본값을 사용한다.
	static const UCombatExperimentPresetsDataAsset* Resolve(const UCombatExperimentPresetsDataAsset* Asset);

	// F7: 현재보다 큰 첫 프리셋, 없으면 첫 프리셋으로 순환한다.
	int32 GetNextLagPreset(int32 CurrentLagMs) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
