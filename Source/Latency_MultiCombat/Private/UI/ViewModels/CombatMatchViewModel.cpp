#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "CombatGameState.h"
#include "CombatPlayerState.h"
#include "Components/HealthComponent.h"

#define LOCTEXT_NAMESPACE "CombatHUD"

void UCombatRosterEntryViewModel::Bind(ACombatPlayerState* InPlayerState, bool bInIsLocalPlayer)
{
	Unbind();
	PlayerState = InPlayerState;
	SetLocalPlayer(bInIsLocalPlayer);
	if (!InPlayerState)
	{
		return;
	}
	InPlayerState->OnStatsChanged.AddUObject(this, &UCombatRosterEntryViewModel::HandleStatsChanged);
	if (InPlayerState->Health)
	{
		InPlayerState->Health->OnVitalsChanged.AddUObject(this, &UCombatRosterEntryViewModel::HandleVitalsChanged);
	}
	HandleStatsChanged(InPlayerState);
	HandleVitalsChanged(InPlayerState->Health);
}

void UCombatRosterEntryViewModel::SetLocalPlayer(bool bInIsLocalPlayer)
{
	UE_MVVM_SET_PROPERTY_VALUE(bIsLocalPlayer, bInIsLocalPlayer);
}

void UCombatRosterEntryViewModel::Unbind()
{
	if (ACombatPlayerState* Previous = PlayerState.Get())
	{
		Previous->OnStatsChanged.RemoveAll(this);
		if (Previous->Health)
		{
			Previous->Health->OnVitalsChanged.RemoveAll(this);
		}
	}
	PlayerState.Reset();
}

void UCombatRosterEntryViewModel::HandleStatsChanged(const ACombatPlayerState* InPlayerState)
{
	if (!InPlayerState)
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(PlayerName, FText::FromString(InPlayerState->GetPlayerName()));
	UE_MVVM_SET_PROPERTY_VALUE(TeamName, UCombatPlayerViewModel::GetTeamDisplayName(InPlayerState->Team));
	UE_MVVM_SET_PROPERTY_VALUE(TeamColor, UCombatPlayerViewModel::GetTeamDisplayColor(InPlayerState->Team));
	UE_MVVM_SET_PROPERTY_VALUE(Kills, InPlayerState->KillCount);
	UE_MVVM_SET_PROPERTY_VALUE(Deaths, InPlayerState->DeathCount);
}

void UCombatRosterEntryViewModel::HandleVitalsChanged(const UHealthComponent* HealthComponent)
{
	UE_MVVM_SET_PROPERTY_VALUE(Health, HealthComponent ? HealthComponent->GetHealth() : 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(bIsDead, HealthComponent && HealthComponent->IsDead());
}

void UCombatMatchViewModel::SetMatch(const ACombatGameState* GameState)
{
	UE_MVVM_SET_PROPERTY_VALUE(RedScore, GameState ? GameState->RedTeamScore : 0);
	UE_MVVM_SET_PROPERTY_VALUE(BlueScore, GameState ? GameState->BlueTeamScore : 0);
	UE_MVVM_SET_PROPERTY_VALUE(ScoreToWin, GameState ? GameState->ScoreToWin : 0);
	UE_MVVM_SET_PROPERTY_VALUE(bMatchEnded, GameState && GameState->bMatchEnded);
	const ETeamSide Winner = GameState && GameState->bMatchEnded ? GameState->WinningTeam : ETeamSide::Neutral;
	UE_MVVM_SET_PROPERTY_VALUE(WinnerText, Winner == ETeamSide::Red ? LOCTEXT("RedWins", "레드팀 승리")
			: Winner == ETeamSide::Blue								 ? LOCTEXT("BlueWins", "블루팀 승리")
																	 : FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(WinnerColor, UCombatPlayerViewModel::GetTeamDisplayColor(Winner));
}

void UCombatMatchViewModel::SetRoster(const ACombatGameState* GameState, const APlayerState* LocalPlayerState)
{
	TArray<TObjectPtr<UCombatRosterEntryViewModel>> NewRoster;
	if (GameState)
	{
		for (APlayerState* Player : GameState->PlayerArray)
		{
			ACombatPlayerState* CombatPlayer = Cast<ACombatPlayerState>(Player);
			if (!IsValid(CombatPlayer))
			{
				continue;
			}
			TObjectPtr<UCombatRosterEntryViewModel>* Existing = Roster.FindByPredicate(
				[CombatPlayer](const UCombatRosterEntryViewModel* Entry)
				{ return Entry && Entry->GetPlayerState() == CombatPlayer; });
			UCombatRosterEntryViewModel* Entry = Existing ? Existing->Get() : NewObject<UCombatRosterEntryViewModel>(this);
			if (Existing)
			{
				Entry->SetLocalPlayer(CombatPlayer == LocalPlayerState);
			}
			else
			{
				Entry->Bind(CombatPlayer, CombatPlayer == LocalPlayerState);
			}
			NewRoster.Add(Entry);
		}
	}
	for (UCombatRosterEntryViewModel* Old : Roster)
	{
		if (Old && !NewRoster.Contains(Old))
		{
			Old->Unbind();
		}
	}
	UE_MVVM_SET_PROPERTY_VALUE(Roster, NewRoster);
}

void UCombatMatchViewModel::ClearRoster()
{
	SetRoster(nullptr, nullptr);
}

#undef LOCTEXT_NAMESPACE
