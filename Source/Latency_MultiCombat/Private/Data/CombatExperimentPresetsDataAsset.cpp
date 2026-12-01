#include "Data/CombatExperimentPresetsDataAsset.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "CombatExperimentPresets"

UCombatExperimentPresetsDataAsset::UCombatExperimentPresetsDataAsset()
{
	LagPresetsMs = {0, 50, 100, 150, 200, 500};
	BaselinePreset.Kind = ECombatExperimentKind::Baseline;
	BaselinePreset.bMovingTarget = false;
	BaselinePreset.bIntentionalMisses = false;
	BaselinePreset.Repetitions = 3;
	ComparisonPreset.Kind = ECombatExperimentKind::RewindComparison;
	ComparisonPreset.bMovingTarget = true;
	ComparisonPreset.bIntentionalMisses = false;
	ComparisonPreset.Repetitions = 1;
}

const UCombatExperimentPresetsDataAsset* UCombatExperimentPresetsDataAsset::Resolve(
	const UCombatExperimentPresetsDataAsset* Asset)
{
	return Asset ? Asset : GetDefault<UCombatExperimentPresetsDataAsset>();
}

int32 UCombatExperimentPresetsDataAsset::GetNextLagPreset(int32 CurrentLagMs) const
{
	for (const int32 Preset : LagPresetsMs)
	{
		if (Preset > CurrentLagMs)
		{
			return Preset;
		}
	}
	return LagPresetsMs.Num() > 0 ? LagPresetsMs[0] : 0;
}

FPrimaryAssetId UCombatExperimentPresetsDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ExperimentPresets"), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UCombatExperimentPresetsDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (LagPresetsMs.Num() == 0)
	{
		Context.AddError(LOCTEXT("NoPresets", "LagPresetsMs에 프리셋이 하나 이상 있어야 합니다."));
		Result = EDataValidationResult::Invalid;
	}
	for (int32 Index = 0; Index < LagPresetsMs.Num(); ++Index)
	{
		if (!FCombatExperimentState::IsValidLag(LagPresetsMs[Index]))
		{
			Context.AddError(FText::Format(LOCTEXT("InvalidLag", "LagPresetsMs[{0}]={1}은 서버가 거절하는 값입니다(0~{2}, 50ms 단위)."),
				Index, LagPresetsMs[Index], FCombatExperimentState::MaxPacketLagMs));
			Result = EDataValidationResult::Invalid;
		}
		if (Index > 0 && LagPresetsMs[Index] <= LagPresetsMs[Index - 1])
		{
			Context.AddError(LOCTEXT("Unsorted", "LagPresetsMs는 오름차순이어야 F7 순환 순서가 유지됩니다."));
			Result = EDataValidationResult::Invalid;
		}
	}
	if (LagStepMs <= 0 || LagStepMs % 50 != 0)
	{
		Context.AddError(LOCTEXT("Step", "LagStepMs는 50의 배수여야 합니다."));
		Result = EDataValidationResult::Invalid;
	}
	if (!BaselinePreset.IsValid() || !ComparisonPreset.IsValid())
	{
		Context.AddError(LOCTEXT("Scenario", "시나리오 프리셋이 FCombatScenarioSettings::IsValid 범위를 벗어납니다."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
