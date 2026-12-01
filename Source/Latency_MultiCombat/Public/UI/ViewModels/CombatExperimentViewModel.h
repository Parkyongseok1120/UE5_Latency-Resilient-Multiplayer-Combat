#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "CombatExperimentViewModel.generated.h"

class ACombatPlayerController;
class UCombatExperimentPresetsDataAsset;

// 실시간 실험 조건(리와인드·지연·시나리오)의 표시 상태와 조작 명령.
// 버튼은 이 VM의 명령 함수만 호출하고, 규칙(프리셋·범위·조작 가능 여부)은 여기와 PlayerController에 있다.
UCLASS(BlueprintType, DisplayName = "Combat Experiment Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatExperimentViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Initialize(ACombatPlayerController* InController, const UCombatExperimentPresetsDataAsset* InPresets);
	// 복제된 실험 상태·요청 대기·시나리오 진행을 다시 읽는다. 값이 같으면 알림이 나가지 않는다.
	void Refresh();
	void SetPanelOpen(bool bOpen);
	void SetControlsOpen(bool bOpen);
	const UCombatExperimentPresetsDataAsset* GetPresets() const;

	bool IsPanelOpen() const { return bPanelOpen; }
	bool IsControlsOpen() const { return bControlsOpen; }
	bool IsSettingsTabOpen() const { return bSettingsTabOpen; }

	// --- 명령: 조작 패널이 열려 있을 때만 서버에 요청한다 ---
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SelectLag(int32 LagMs);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void StepLag(int32 Direction);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SetRewindEnabled(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void ResetMetrics();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void ToggleSettingsTab();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SelectBaselinePreset();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SelectComparisonPreset();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SetMovingTarget(bool bMoving);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void SetIntentionalMisses(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void AdjustDistance(int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void AdjustShots(int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void AdjustRepetitions(int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void StartScenario();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void StopScenario();
	UFUNCTION(BlueprintCallable, Category = "Experiment|Commands")
	void CloseControls();

	// 프리셋 버튼 선택 상태(WBP 변환 함수용).
	UFUNCTION(BlueprintPure, Category = "Experiment")
	bool IsLagSelected(int32 LagMs) const { return PacketLagMs == LagMs; }

private:
	bool CanEdit() const;
	void RequestScenarioChange(TFunctionRef<void(struct FCombatScenarioSettings&)> Mutate);

	TWeakObjectPtr<ACombatPlayerController> Controller;
	UPROPERTY(Transient)
	TObjectPtr<const UCombatExperimentPresetsDataAsset> Presets;

	// --- 패널 상태 ---
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Panel", meta = (AllowPrivateAccess = "true"))
	bool bPanelOpen = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Panel", meta = (AllowPrivateAccess = "true"))
	bool bControlsOpen = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Panel", meta = (AllowPrivateAccess = "true"))
	bool bSettingsTabOpen = false;
	// 서버 요청 가능(라이브 실험 지원 && 요청 대기 아님 && 시나리오 진행 아님).
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Panel", meta = (AllowPrivateAccess = "true"))
	bool bCanEdit = false;

	// --- 조건 ---
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	bool bRewindEnabled = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	int32 PacketLagMs = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	int32 Revision = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	bool bRequestPending = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	bool bCanDecreaseLag = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	bool bCanIncreaseLag = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	TArray<int32> LagPresetsMs;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	FText NetModeText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	bool bTimeSynced = false;
	// 요청 거절·시나리오 알림. 비어 있으면 표시하지 않는다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Condition", meta = (AllowPrivateAccess = "true"))
	FText NoticeText;

	// --- 시나리오 ---
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bBaselineScenario = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bMovingTarget = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bIntentionalMisses = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 DistanceMeters = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 ShotsPerRun = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 Repetitions = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 PlannedPasses = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 PlannedShots = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bScenarioBusy = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bCanStopScenario = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	bool bHasScenarioRun = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	FText ScenarioProgressText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 OffHits = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 OffShots = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 OnHits = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scenario", meta = (AllowPrivateAccess = "true"))
	int32 OnShots = 0;
};
