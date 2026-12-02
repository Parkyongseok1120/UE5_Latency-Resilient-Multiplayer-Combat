#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatTimeSyncComponent.generated.h"

// 왕복 시간의 절반으로 서버 시계를 맞춤. 최종 시각 검사는 서버에서 처리함.
// 서버 시각은 서버의 월드 시간(리와인드 기록과 같은 기준)이고, 클라이언트는 이를 실제 시간으로 추정함.
// 월드 시간은 프레임당 최대 MaxUndilatedFrameTime(기본 0.4초)만 흐르므로, 그대로 쓰면 긴 히치 뒤
// 다음 동기화 전까지 추정이 서버보다 뒤처져 샷이 TooOld로 거부됨. 이 게임은 시간 배속이나 일시정지를 쓰지 않음.
UCLASS()
class LATENCY_MULTICOMBAT_API UCombatTimeSyncComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatTimeSyncComponent();
	bool IsReady() const;
	double GetServerTime() const;
	float GetRoundTripSeconds() const { return RoundTripSeconds; }

protected:
	virtual void TickComponent(
		float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	friend struct FCombatTimeSyncTestAccess;

	// 히치 중에도 실제로 흐른 만큼 늘어나는 클라이언트 시계.
	double GetLocalClock() const;

	UFUNCTION(Server, Unreliable)
	void ServerRequestTime(uint32 RequestId, double SentAt);
	UFUNCTION(Client, Unreliable)
	void ClientReceiveTime(uint32 RequestId, double SentAt, double ServerTime);
	double LastRequestAt = -100.0;
	double LastServerRequestAt = -100.0;
	double Offset = 0.0;
	float RoundTripSeconds = 0.f;
	uint32 RequestSequence = 0;
	bool bReady = false;
};
