#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "CombatGameState.h"
#include "CombatPlayerController.h"
#include "Components/CombatScenarioComponent.h"
#include "Components/CombatTimeSyncComponent.h"
#include "Data/CombatExperimentPresetsDataAsset.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "CombatExperiment"

namespace
{
FText GetNetModeText(const UWorld* World)
{
	switch (World ? World->GetNetMode() : NM_Standalone)
	{
		case NM_Client:
			return LOCTEXT("Client", "클라이언트");
		case NM_ListenServer:
			return LOCTEXT("Host", "호스트");
		case NM_DedicatedServer:
			return LOCTEXT("Dedicated", "전용 서버");
		default:
			return LOCTEXT("Standalone", "단독 실행");
	}
}
}

void UCombatExperimentViewModel::Initialize(
	ACombatPlayerController* InController, const UCombatExperimentPresetsDataAsset* InPresets)
{
	Controller = InController;
	Presets = UCombatExperimentPresetsDataAsset::Resolve(InPresets);
	UE_MVVM_SET_PROPERTY_VALUE(LagPresetsMs, Presets->LagPresetsMs);
	Refresh();
}

const UCombatExperimentPresetsDataAsset* UCombatExperimentViewModel::GetPresets() const
{
	return UCombatExperimentPresetsDataAsset::Resolve(Presets);
}

void UCombatExperimentViewModel::Refresh()
{
	const ACombatPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	const ACombatGameState* GS = World ? World->GetGameState<ACombatGameState>() : nullptr;
	const UCombatScenarioComponent* Runner = GS ? GS->ScenarioRunner.Get() : nullptr;
	const bool bPending = PC && PC->IsExperimentRequestPending();
	const bool bBusy = Runner && Runner->IsBusy();

	UE_MVVM_SET_PROPERTY_VALUE(bRequestPending, bPending);
	UE_MVVM_SET_PROPERTY_VALUE(bScenarioBusy, bBusy);
	UE_MVVM_SET_PROPERTY_VALUE(bCanEdit, ACombatGameState::SupportsLiveExperiments() && PC && GS && !bPending && !bBusy);
	UE_MVVM_SET_PROPERTY_VALUE(bRewindEnabled, GS && GS->LagCompensation.bEnabled);
	const int32 Lag = GS ? GS->Experiment.PacketLagMs : 0;
	UE_MVVM_SET_PROPERTY_VALUE(PacketLagMs, Lag);
	UE_MVVM_SET_PROPERTY_VALUE(Revision, GS ? static_cast<int32>(GS->Experiment.Revision) : 0);
	UE_MVVM_SET_PROPERTY_VALUE(bCanDecreaseLag, bCanEdit && Lag > 0);
	UE_MVVM_SET_PROPERTY_VALUE(bCanIncreaseLag, bCanEdit && Lag < FCombatExperimentState::MaxPacketLagMs);
	UE_MVVM_SET_PROPERTY_VALUE(NetModeText, GetNetModeText(World));
	UE_MVVM_SET_PROPERTY_VALUE(bTimeSynced, PC && PC->TimeSync && PC->TimeSync->IsReady());

	const FCombatScenarioSettings Settings = GS ? GS->Experiment.Scenario : FCombatScenarioSettings();
	UE_MVVM_SET_PROPERTY_VALUE(bBaselineScenario, Settings.Kind == ECombatExperimentKind::Baseline);
	UE_MVVM_SET_PROPERTY_VALUE(bMovingTarget, Settings.bMovingTarget);
	UE_MVVM_SET_PROPERTY_VALUE(bIntentionalMisses, Settings.bIntentionalMisses);
	UE_MVVM_SET_PROPERTY_VALUE(DistanceMeters, Settings.DistanceMeters);
	UE_MVVM_SET_PROPERTY_VALUE(ShotsPerRun, Settings.ShotsPerRun);
	UE_MVVM_SET_PROPERTY_VALUE(Repetitions, Settings.Repetitions);
	UE_MVVM_SET_PROPERTY_VALUE(PlannedPasses, Settings.PassCount());
	UE_MVVM_SET_PROPERTY_VALUE(PlannedShots, Settings.PassCount() * Settings.ShotsPerRun);

	const FCombatScenarioRun Run = Runner ? Runner->GetState() : FCombatScenarioRun();
	UE_MVVM_SET_PROPERTY_VALUE(bHasScenarioRun, Run.RunId != 0);
	UE_MVVM_SET_PROPERTY_VALUE(bCanStopScenario, bBusy && Run.Stage != ECombatScenarioStage::Stopping);
	UE_MVVM_SET_PROPERTY_VALUE(ScenarioProgressText, Runner ? FText::FromString(Runner->GetProgressLabel()) : FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(OffHits, Run.Off.Hits);
	UE_MVVM_SET_PROPERTY_VALUE(OffShots, Run.Off.Shots);
	UE_MVVM_SET_PROPERTY_VALUE(OnHits, Run.On.Hits);
	UE_MVVM_SET_PROPERTY_VALUE(OnShots, Run.On.Shots);

	FString Notice = PC ? PC->GetExperimentNotice() : FString();
	if (Notice.IsEmpty())
	{
		Notice = Run.Notice;
	}
	UE_MVVM_SET_PROPERTY_VALUE(NoticeText, FText::FromString(Notice));
}

void UCombatExperimentViewModel::SetPanelOpen(bool bOpen)
{
	UE_MVVM_SET_PROPERTY_VALUE(bPanelOpen, bOpen);
}

void UCombatExperimentViewModel::SetControlsOpen(bool bOpen)
{
	UE_MVVM_SET_PROPERTY_VALUE(bControlsOpen, bOpen);
}

bool UCombatExperimentViewModel::CanEdit() const
{
	return bControlsOpen && Controller.IsValid();
}

void UCombatExperimentViewModel::SelectLag(int32 LagMs)
{
	const ACombatGameState* GS = Controller.IsValid() ? Controller->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	if (CanEdit() && GS && LagMs != GS->Experiment.PacketLagMs)
	{
		Controller->RequestExperiment(GS->LagCompensation.bEnabled, LagMs);
		Refresh();
	}
}

void UCombatExperimentViewModel::StepLag(int32 Direction)
{
	const ACombatGameState* GS = Controller.IsValid() ? Controller->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	if (CanEdit() && GS && Direction != 0)
	{
		Controller->RequestExperiment(
			GS->LagCompensation.bEnabled, GS->Experiment.PacketLagMs + FMath::Sign(Direction) * GetPresets()->LagStepMs);
		Refresh();
	}
}

void UCombatExperimentViewModel::SetRewindEnabled(bool bEnabled)
{
	const ACombatGameState* GS = Controller.IsValid() ? Controller->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	if (CanEdit() && GS && bEnabled != GS->LagCompensation.bEnabled)
	{
		Controller->RequestExperiment(bEnabled, GS->Experiment.PacketLagMs);
		Refresh();
	}
}

void UCombatExperimentViewModel::ResetMetrics()
{
	if (CanEdit())
	{
		Controller->ResetExperimentMetrics();
		Refresh();
	}
}

void UCombatExperimentViewModel::ToggleSettingsTab()
{
	// 통계 보기 / 실험 설정 보기 전환. 표시 상태일 뿐 조건을 바꾸지 않는다.
	UE_MVVM_SET_PROPERTY_VALUE(bSettingsTabOpen, !bSettingsTabOpen);
}

void UCombatExperimentViewModel::RequestScenarioChange(TFunctionRef<void(FCombatScenarioSettings&)> Mutate)
{
	const ACombatGameState* GS = Controller.IsValid() ? Controller->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	if (!CanEdit() || !GS || GS->ScenarioRunner->IsBusy() || Controller->IsExperimentRequestPending())
	{
		return;
	}
	FCombatScenarioSettings Settings = GS->Experiment.Scenario;
	Mutate(Settings);
	Controller->RequestScenario(Settings);
	Refresh();
}

void UCombatExperimentViewModel::SelectBaselinePreset()
{
	const FCombatScenarioSettings Preset = GetPresets()->BaselinePreset;
	RequestScenarioChange([&Preset](FCombatScenarioSettings& Settings)
		{
			Settings.Kind = Preset.Kind;
			Settings.bMovingTarget = Preset.bMovingTarget;
			Settings.bIntentionalMisses = Preset.bIntentionalMisses;
			Settings.Repetitions = Preset.Repetitions;
		});
}

void UCombatExperimentViewModel::SelectComparisonPreset()
{
	const FCombatScenarioSettings Preset = GetPresets()->ComparisonPreset;
	RequestScenarioChange([&Preset](FCombatScenarioSettings& Settings)
		{
			Settings.Kind = Preset.Kind;
			Settings.bMovingTarget = Preset.bMovingTarget;
			Settings.bIntentionalMisses = Preset.bIntentionalMisses;
			Settings.Repetitions = Preset.Repetitions;
		});
}

void UCombatExperimentViewModel::SetMovingTarget(bool bMoving)
{
	RequestScenarioChange([bMoving](FCombatScenarioSettings& Settings) { Settings.bMovingTarget = bMoving; });
}

void UCombatExperimentViewModel::SetIntentionalMisses(bool bEnabled)
{
	// 의도적 빗맞힘은 보정 비교 실험에서만 의미가 있다. 판단은 캐시가 아니라 복제된 현재 설정으로 한다.
	const ACombatGameState* GS = Controller.IsValid() ? Controller->GetWorld()->GetGameState<ACombatGameState>() : nullptr;
	if (bEnabled && (!GS || GS->Experiment.Scenario.Kind != ECombatExperimentKind::RewindComparison))
	{
		return;
	}
	RequestScenarioChange([bEnabled](FCombatScenarioSettings& Settings) { Settings.bIntentionalMisses = bEnabled; });
}

void UCombatExperimentViewModel::AdjustDistance(int32 Delta)
{
	RequestScenarioChange([Delta](FCombatScenarioSettings& Settings) { Settings.DistanceMeters += Delta; });
}

void UCombatExperimentViewModel::AdjustShots(int32 Delta)
{
	RequestScenarioChange([Delta](FCombatScenarioSettings& Settings) { Settings.ShotsPerRun += Delta; });
}

void UCombatExperimentViewModel::AdjustRepetitions(int32 Delta)
{
	RequestScenarioChange([Delta](FCombatScenarioSettings& Settings) { Settings.Repetitions += Delta; });
}

void UCombatExperimentViewModel::StartScenario()
{
	if (CanEdit())
	{
		Controller->RequestScenarioRunning(true);
		Refresh();
	}
}

void UCombatExperimentViewModel::StopScenario()
{
	if (CanEdit())
	{
		Controller->RequestScenarioRunning(false);
		Refresh();
	}
}

void UCombatExperimentViewModel::CloseControls()
{
	if (ACombatPlayerController* PC = Controller.Get())
	{
		PC->SetExperimentControlsOpen(false);
	}
}

#undef LOCTEXT_NAMESPACE
