#include "Components/CombatTimeSyncComponent.h"
#include "Data/CombatNetworkDataAsset.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"

namespace
{
// Replies are dispatched before the frame's delta reaches the clock, so a reply that waited out a longer
// frame than this in the socket would be timed with a round trip that is too short.
constexpr double MaxSampleFrameSeconds = 0.5;
}

UCombatTimeSyncComponent::UCombatTimeSyncComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
}

bool UCombatTimeSyncComponent::IsReady() const
{
	return GetOwner()->HasAuthority() || bReady;
}

double UCombatTimeSyncComponent::GetServerTime() const
{
	return GetOwner()->HasAuthority() ? GetWorld()->GetTimeSeconds() : GetLocalClock() + Offset;
}

double UCombatTimeSyncComponent::GetLocalClock() const
{
	// RealTimeSeconds gets each frame's full delta; TimeSeconds is clamped by AWorldSettings::FixupDeltaSeconds.
	return GetWorld()->GetRealTimeSeconds();
}

void UCombatTimeSyncComponent::TickComponent(
	float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || PC->HasAuthority() || !PC->IsLocalController())
	{
		return;
	}
	const double Now = GetLocalClock();
	if (Now - LastRequestAt >= FLagCompensationSettings::Get(GetWorld()).ClockSyncInterval)
	{
		LastRequestAt = Now;
		ServerRequestTime(++RequestSequence, Now);
	}
}

void UCombatTimeSyncComponent::ServerRequestTime_Implementation(uint32 RequestId, double SentAt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (FMath::IsFinite(SentAt) && Now - LastServerRequestAt >= 0.1)
	{
		LastServerRequestAt = Now;
		ClientReceiveTime(RequestId, SentAt, Now);
	}
}

void UCombatTimeSyncComponent::ClientReceiveTime_Implementation(uint32 RequestId, double SentAt, double ServerTime)
{
	const double Now = GetLocalClock();
	const double RTT = Now - SentAt;
	if (RequestId != RequestSequence || SentAt != LastRequestAt || !FMath::IsFinite(ServerTime) || RTT < 0.0 ||
		RTT > 3.0)
	{
		return;
	}
	// Keep the current estimate (it runs on real time) and let the next request replace this sample.
	if (bReady && FApp::GetDeltaTime() > MaxSampleFrameSeconds)
	{
		return;
	}
	RoundTripSeconds = RTT;
	Offset = ServerTime + RTT * 0.5 - Now;
	bReady = true;
}
