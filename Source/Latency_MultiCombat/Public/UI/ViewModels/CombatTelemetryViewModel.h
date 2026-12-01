#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "CombatTelemetryViewModel.generated.h"

class UCombatTelemetryComponent;
class ACombatPlayerController;
struct FCombatMetricStats;

// 지표 표의 한 줄(현재/평균/최소/최대). ListView 아이템 또는 고정 행 위젯에 바인딩한다.
UCLASS(BlueprintType, DisplayName = "Combat Metric Row Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatMetricRowViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& InLabel, bool bInNetworkMetric);
	void SetStats(const FCombatMetricStats& Stats);

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	FText Label;
	// 통신·프레임 계열(true)과 사격 판정 계열(false). 행 색상 구분용.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	bool bNetworkMetric = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	bool bHasSamples = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	float Current = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	float Average = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	float Minimum = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Metric", meta = (AllowPrivateAccess = "true"))
	float Maximum = 0.f;
};

// 로컬 계측(텔레메트리 컴포넌트)의 요약. 측정값은 연속 스트림이라 HUD가 일정 주기로 Refresh한다.
UCLASS(BlueprintType, DisplayName = "Combat Telemetry Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatTelemetryViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Initialize(ACombatPlayerController* InController);
	void Refresh();

	// 그래프 위젯이 링버퍼를 직접 그릴 때 사용한다(읽기 전용).
	const UCombatTelemetryComponent* GetTelemetry() const;
	static float ComputeNetGraphScaleMs(const UCombatTelemetryComponent* Telemetry);
	static float ComputeShotGraphScaleMs(const UCombatTelemetryComponent* Telemetry);

	float GetMaxRewindMs() const { return MaxRewindMs; }
	int32 GetTotalSubmitted() const { return TotalSubmitted; }

private:
	TWeakObjectPtr<ACombatPlayerController> Controller;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	float CurrentRttMs = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	float CurrentFps = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	bool bMeasuring = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UCombatMetricRowViewModel>> MetricRows;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	int32 NetSampleCount = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	int32 AckSampleCount = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Summary", meta = (AllowPrivateAccess = "true"))
	int32 AcceptedSampleCount = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	int32 TotalSubmitted = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	int32 TotalAccepted = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	int32 TotalRejected = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	int32 TotalHits = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	float HitRatePercent = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Shots", meta = (AllowPrivateAccess = "true"))
	FText LastShotText;

	// 그래프 축 라벨용 스케일(ms). 그래프 위젯도 같은 함수로 계산한다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Graph", meta = (AllowPrivateAccess = "true"))
	float NetGraphScaleMs = 100.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Graph", meta = (AllowPrivateAccess = "true"))
	float ShotGraphScaleMs = 150.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Graph", meta = (AllowPrivateAccess = "true"))
	float MaxRewindMs = 750.f;
};
