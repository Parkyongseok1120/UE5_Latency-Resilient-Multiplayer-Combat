// Player State (4v4 Deathmatch)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Data/CombatTypes.h"
#include "CombatPlayerState.generated.h"

class UHealthComponent;
class ACombatPlayerState;
DECLARE_MULTICAST_DELEGATE_OneParam(FCombatPlayerStatsChanged, const ACombatPlayerState*);

UCLASS()
class LATENCY_MULTICOMBAT_API ACombatPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ACombatPlayerState();

	// Team
	UPROPERTY(ReplicatedUsing = OnRep_Stats, BlueprintReadOnly)
	ETeamSide Team;

	// Score
	UPROPERTY(ReplicatedUsing = OnRep_Stats, BlueprintReadOnly)
	int32 KillCount;

	UPROPERTY(ReplicatedUsing = OnRep_Stats, BlueprintReadOnly)
	int32 DeathCount;

	// 팀·K/D·이름 변경. 서버 쓰기와 클라이언트 OnRep 양쪽에서 발화한다.
	FCombatPlayerStatsChanged OnStatsChanged;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UHealthComponent> Health;
	// Server-authoritative team and score updates.
	FORCEINLINE void AddKill()
	{
		if (HasAuthority())
		{
			KillCount++;
			OnStatsChanged.Broadcast(this);
			ForceNetUpdate();
		}
	}
	FORCEINLINE void SetTeam(ETeamSide NewTeam)
	{
		if (HasAuthority())
		{
			Team = NewTeam;
			OnStatsChanged.Broadcast(this);
			ForceNetUpdate();
		}
	}

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_PlayerName() override;

private:
	UFUNCTION()
	void OnRep_Stats();
	void HandleDeath();
};
