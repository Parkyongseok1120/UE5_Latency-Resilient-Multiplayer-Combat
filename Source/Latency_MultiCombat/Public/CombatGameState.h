// Game State (4v4 Deathmatch)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Data/CombatTypes.h"
#include "Data/CombatNetworkDataAsset.h"
#include "Data/CombatExperimentState.h"
#include "CombatGameState.generated.h"

class ACombatPlayerState;
class URewindBenchmarkComponent;
class UCombatScenarioComponent;
class ACombatGameState;
DECLARE_MULTICAST_DELEGATE_OneParam(FCombatMatchChanged, const ACombatGameState*);
DECLARE_MULTICAST_DELEGATE_OneParam(FCombatRosterChanged, const ACombatGameState*);
DECLARE_MULTICAST_DELEGATE_OneParam(FCombatExperimentChanged, const ACombatGameState*);

UCLASS()
class LATENCY_MULTICOMBAT_API ACombatGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ACombatGameState();
	UPROPERTY(VisibleAnywhere, Category = "Testing")
	TObjectPtr<URewindBenchmarkComponent> RewindBenchmark;
	UPROPERTY(VisibleAnywhere, Category = "Testing")
	TObjectPtr<UCombatScenarioComponent> ScenarioRunner;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Network")
	FLagCompensationSettings LagCompensation;
	UPROPERTY(ReplicatedUsing = OnRep_Experiment)
	FCombatExperimentState Experiment;
	void InitializeExperiment();
	bool SetExperiment(bool bRewindEnabled, int32 PacketLagMs, uint32 ExpectedRevision);
	bool SetScenario(const FCombatScenarioSettings& Settings, uint32 ExpectedRevision);
	static bool SupportsLiveExperiments();

	// Team scores (total kills per team)
	UPROPERTY(ReplicatedUsing = OnRep_Match, BlueprintReadOnly)
	int32 RedTeamScore;

	UPROPERTY(ReplicatedUsing = OnRep_Match, BlueprintReadOnly)
	int32 BlueTeamScore;

	// Win condition (SSOT: configured in editor)
	UPROPERTY(EditDefaultsOnly, Category = "Deathmatch")
	int32 ScoreToWin = 50;

	// Match state
	UPROPERTY(ReplicatedUsing = OnRep_Match, BlueprintReadOnly)
	bool bMatchEnded;

	UPROPERTY(ReplicatedUsing = OnRep_Match, BlueprintReadOnly)
	ETeamSide WinningTeam;

	// 변경 알림. 서버 쓰기와 클라이언트 OnRep 양쪽에서 발화한다.
	FCombatMatchChanged OnMatchChanged;
	FCombatRosterChanged OnRosterChanged;
	FCombatExperimentChanged OnExperimentChanged;
	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

	// --- Team Management ---
	int32 GetTeamMemberCount(ETeamSide Team) const;
	TArray<ACombatPlayerState*> GetTeamMembers(ETeamSide Team) const;

	// Server-authoritative score updates.
	FORCEINLINE void AddKillToTeam(ETeamSide Team)
	{
		if (!HasAuthority() || bMatchEnded)
		{
			return;
		}
		if (Team == ETeamSide::Red)
		{
			RedTeamScore++;
		}
		else if (Team == ETeamSide::Blue)
		{
			BlueTeamScore++;
		}
		OnMatchChanged.Broadcast(this);
		ForceNetUpdate();
	}
	FORCEINLINE bool CheckWinCondition() const
	{
		return bMatchEnded || RedTeamScore >= ScoreToWin || BlueTeamScore >= ScoreToWin;
	}
	void EndMatch(ETeamSide Winner);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Experiment();
	UFUNCTION()
	void OnRep_Match();
};
