#include "UI/ViewModels/CombatTelemetryViewModel.h"
#include "CombatGameState.h"
#include "CombatPlayerController.h"
#include "Components/CombatTelemetryComponent.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "CombatTelemetry"

void UCombatMetricRowViewModel::SetLabel(const FText& InLabel, bool bInNetworkMetric)
{
	UE_MVVM_SET_PROPERTY_VALUE(Label, InLabel);
	UE_MVVM_SET_PROPERTY_VALUE(bNetworkMetric, bInNetworkMetric);
}

void UCombatMetricRowViewModel::SetStats(const FCombatMetricStats& Stats)
{
	UE_MVVM_SET_PROPERTY_VALUE(bHasSamples, Stats.Count > 0);
	UE_MVVM_SET_PROPERTY_VALUE(Current, Stats.Current);
	UE_MVVM_SET_PROPERTY_VALUE(Average, Stats.Average());
	UE_MVVM_SET_PROPERTY_VALUE(Minimum, Stats.Minimum);
	UE_MVVM_SET_PROPERTY_VALUE(Maximum, Stats.Maximum);
}

void UCombatTelemetryViewModel::Initialize(ACombatPlayerController* InController)
{
	Controller = InController;
	const FText Labels[] = {LOCTEXT("Rtt", "왕복(ms)"), LOCTEXT("Fps", "프레임/초"), LOCTEXT("Frame", "프레임(ms)"),
		LOCTEXT("Ack", "응답(ms)"), LOCTEXT("ShotAge", "발사경과(ms)"), LOCTEXT("TargetAge", "되감기(ms)")};
	TArray<TObjectPtr<UCombatMetricRowViewModel>> Rows;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		UCombatMetricRowViewModel* Row = NewObject<UCombatMetricRowViewModel>(this);
		Row->SetLabel(Labels[Index], Index < 3);
		Rows.Add(Row);
	}
	UE_MVVM_SET_PROPERTY_VALUE(MetricRows, Rows);
	Refresh();
}

const UCombatTelemetryComponent* UCombatTelemetryViewModel::GetTelemetry() const
{
	const ACombatPlayerController* PC = Controller.Get();
	return PC ? PC->Telemetry.Get() : nullptr;
}

float UCombatTelemetryViewModel::ComputeNetGraphScaleMs(const UCombatTelemetryComponent* Telemetry)
{
	float Scale = 100.f;
	const int32 Count = Telemetry ? Telemetry->GetNetSampleCount() : 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FCombatNetSample& Sample = Telemetry->GetNetSampleAt(Index);
		Scale = FMath::Max3(Scale, Sample.RttMs * 1.15f, Sample.FrameMs * 1.15f);
	}
	return FMath::CeilToFloat(Scale / 50.f) * 50.f;
}

float UCombatTelemetryViewModel::ComputeShotGraphScaleMs(const UCombatTelemetryComponent* Telemetry)
{
	float Scale = 150.f;
	const int32 Count = Telemetry ? Telemetry->GetShotSampleCount() : 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FCombatShotTelemetry& Shot = Telemetry->GetShotSampleAt(Index);
		Scale = FMath::Max3(Scale, Shot.AckMs * 1.15f, Shot.TargetAgeMs * 1.15f);
	}
	return FMath::CeilToFloat(Scale / 50.f) * 50.f;
}

void UCombatTelemetryViewModel::Refresh()
{
	const UCombatTelemetryComponent* Telemetry = GetTelemetry();
	const FCombatTelemetrySummary Summary = Telemetry ? Telemetry->GetSummary() : FCombatTelemetrySummary();
	UE_MVVM_SET_PROPERTY_VALUE(CurrentRttMs, Summary.CurrentRttMs);
	UE_MVVM_SET_PROPERTY_VALUE(CurrentFps, Summary.CurrentFps);
	UE_MVVM_SET_PROPERTY_VALUE(bMeasuring, Telemetry && Telemetry->IsMeasuring());

	const FCombatMetricStats* Stats[] = {
		&Summary.Rtt, &Summary.Fps, &Summary.Frame, &Summary.Ack, &Summary.ShotAge, &Summary.TargetAge};
	for (int32 Index = 0; Index < MetricRows.Num() && Index < UE_ARRAY_COUNT(Stats); ++Index)
	{
		MetricRows[Index]->SetStats(*Stats[Index]);
	}
	UE_MVVM_SET_PROPERTY_VALUE(NetSampleCount, static_cast<int32>(Summary.Rtt.Count));
	UE_MVVM_SET_PROPERTY_VALUE(AckSampleCount, static_cast<int32>(Summary.Ack.Count));
	UE_MVVM_SET_PROPERTY_VALUE(AcceptedSampleCount, static_cast<int32>(Summary.ShotAge.Count));

	UE_MVVM_SET_PROPERTY_VALUE(TotalSubmitted, Summary.TotalSubmitted);
	UE_MVVM_SET_PROPERTY_VALUE(TotalAccepted, Summary.TotalAccepted);
	UE_MVVM_SET_PROPERTY_VALUE(TotalRejected, Summary.TotalRejected);
	UE_MVVM_SET_PROPERTY_VALUE(TotalHits, Summary.TotalHits);
	UE_MVVM_SET_PROPERTY_VALUE(
		HitRatePercent, Summary.TotalAccepted > 0 ? 100.f * Summary.TotalHits / Summary.TotalAccepted : 0.f);

	FCombatShotTelemetry Last;
	FText LastText = LOCTEXT("NoShot", "좌클릭으로 사격하면 측정값을 표시합니다");
	if (Telemetry && Telemetry->GetLastShot(Last))
	{
		const FText Outcome = Last.Rejection != EShotRejection::None
			? FText::FromString(UCombatTelemetryComponent::RejectionToString(Last.Rejection))
			: Last.bDamagedPlayer ? LOCTEXT("Hit", "명중")
								  : LOCTEXT("Miss", "빗나감");
		LastText = FText::Format(LOCTEXT("LastShot", "최근 #{0}: {1} [{2}]"), FText::AsNumber(Last.ShotId), Outcome,
			Last.bUsedRewind ? LOCTEXT("Rewind", "리와인드") : LOCTEXT("Current", "현재 판정"));
	}
	UE_MVVM_SET_PROPERTY_VALUE(LastShotText, LastText);

	UE_MVVM_SET_PROPERTY_VALUE(NetGraphScaleMs, ComputeNetGraphScaleMs(Telemetry));
	UE_MVVM_SET_PROPERTY_VALUE(ShotGraphScaleMs, ComputeShotGraphScaleMs(Telemetry));
	const ACombatPlayerController* PC = Controller.Get();
	const ACombatGameState* GS = PC && PC->GetWorld() ? PC->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	UE_MVVM_SET_PROPERTY_VALUE(MaxRewindMs, GS ? GS->LagCompensation.MaxRewindSeconds * 1000.f : 750.f);
}

#undef LOCTEXT_NAMESPACE
