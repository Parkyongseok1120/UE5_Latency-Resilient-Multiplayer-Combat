// Player Controller (Enhanced Input)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Data/CombatExperimentState.h"
#include "Data/CombatShotCommand.h"
#include "CombatPlayerController.generated.h"

class UCombatBenchmarkComponent;
class UCombatSmokeComponent;
class UCombatTelemetryComponent;
class UCombatTimeSyncComponent;
class UCombatFeedbackComponent;
class ACombatHUD;

UCLASS()
class LATENCY_MULTICOMBAT_API ACombatPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACombatPlayerController();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UCombatTimeSyncComponent> TimeSync;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	TObjectPtr<UCombatTelemetryComponent> Telemetry;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<UCombatFeedbackComponent> Feedback;
	UPROPERTY(VisibleAnywhere, Category = "Testing")
	TObjectPtr<UCombatBenchmarkComponent> Benchmark;
	UPROPERTY(VisibleAnywhere, Category = "Testing")
	TObjectPtr<UCombatSmokeComponent> Smoke;

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	void RequestExperiment(bool bRewindEnabled, int32 PacketLagMs);
	void RequestScenario(const FCombatScenarioSettings& Settings);
	void RequestScenarioRunning(bool bStart);
	bool IsScenarioParticipant() const;
	UFUNCTION(Server, Reliable)
	void ServerScenarioSample(uint32 RunId, int32 Pass, int32 SampleIndex, FCombatShotResponse Response, float AckMs);
	bool IsExperimentRequestPending() const;
	// UI 표시 상태는 HUD의 Experiment ViewModel이 소유한다. 아래는 입력을 HUD로 전달하는 얇은 진입점이다.
	void ToggleExperimentPanel();
	bool IsExperimentPanelOpen() const;
	void ToggleExperimentCursor();
	void SetExperimentControlsOpen(bool bOpen);
	bool IsExperimentControlsOpen() const;
	// 조작 패널 위젯의 활성/비활성(Back 키 포함)을 HUD에 반영한다.
	void HandleExperimentControlsActivated(bool bActive);
	// UI가 열리면 누르고 있던 발사·정조준을 해제한다.
	void ReleaseCombatInput();
	bool IsCombatInputBlockedByUI() const;
	void ToggleExperimentRewind();
	void CycleExperimentLag();
	void ResetExperimentMetrics();
	const FString& GetExperimentNotice() const { return ExperimentNotice; }

private:
	ACombatHUD* GetCombatHUD() const;
	UFUNCTION(Server, Reliable)
	void ServerSetExperiment(bool bRewindEnabled, int32 PacketLagMs, uint32 ExpectedRevision);
	UFUNCTION(Server, Reliable)
	void ServerSetScenario(FCombatScenarioSettings Settings, uint32 ExpectedRevision);
	UFUNCTION(Server, Reliable)
	void ServerSetScenarioRunning(bool bStart, uint32 ExpectedRevision, uint32 ExpectedRunId);
	UFUNCTION(Client, Reliable)
	void ClientScenarioNotice(const FString& Notice);
	UFUNCTION(Client, Reliable)
	void ClientExperimentRequestResult(bool bAccepted);
	bool bExperimentRequestPending = false;
	uint32 RequestedExperimentRevision = 0;
	FString ExperimentNotice;
};
