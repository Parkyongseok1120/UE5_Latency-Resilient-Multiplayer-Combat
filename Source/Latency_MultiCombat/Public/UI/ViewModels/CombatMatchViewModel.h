#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Data/CombatTypes.h"
#include "CombatMatchViewModel.generated.h"

class ACombatGameState;
class ACombatPlayerState;
class APlayerState;
class UHealthComponent;

// 로스터 한 줄. 자기 PlayerState와 HealthComponent의 변경 알림을 직접 구독한다. ListView 아이템으로 쓰인다.
UCLASS(BlueprintType, DisplayName = "Combat Roster Entry Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatRosterEntryViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Bind(ACombatPlayerState* InPlayerState, bool bInIsLocalPlayer);
	void Unbind();
	void SetLocalPlayer(bool bInIsLocalPlayer);
	const ACombatPlayerState* GetPlayerState() const { return PlayerState.Get(); }
	float GetHealth() const { return Health; }
	int32 GetKills() const { return Kills; }

private:
	void HandleStatsChanged(const ACombatPlayerState* InPlayerState);
	void HandleVitalsChanged(const UHealthComponent* HealthComponent);

	TWeakObjectPtr<ACombatPlayerState> PlayerState;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	FText PlayerName;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	FText TeamName;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	FLinearColor TeamColor = FLinearColor::White;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	float Health = 0.f;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	int32 Deaths = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	bool bIsDead = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	bool bIsLocalPlayer = false;
};

// 팀 점수·경기 종료·로스터. GameState 변경 알림으로 갱신된다.
UCLASS(BlueprintType, DisplayName = "Combat Match Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatMatchViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetMatch(const ACombatGameState* GameState);
	// PlayerArray가 바뀌었을 때만 호출한다. 기존 행 VM은 PlayerState가 같으면 재사용한다.
	void SetRoster(const ACombatGameState* GameState, const APlayerState* LocalPlayerState);
	void ClearRoster();

	int32 GetRedScore() const { return RedScore; }
	bool IsMatchEnded() const { return bMatchEnded; }
	const TArray<TObjectPtr<UCombatRosterEntryViewModel>>& GetRoster() const { return Roster; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Score", meta = (AllowPrivateAccess = "true"))
	int32 RedScore = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Score", meta = (AllowPrivateAccess = "true"))
	int32 BlueScore = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Score", meta = (AllowPrivateAccess = "true"))
	int32 ScoreToWin = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Match", meta = (AllowPrivateAccess = "true"))
	bool bMatchEnded = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Match", meta = (AllowPrivateAccess = "true"))
	FText WinnerText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Match", meta = (AllowPrivateAccess = "true"))
	FLinearColor WinnerColor = FLinearColor::White;
	// ListView는 View Binding 변환 함수(Set List Items)로 이 배열을 받는다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Roster", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UCombatRosterEntryViewModel>> Roster;
};
