#include "CombatSessionSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "CombatSession"

void UCombatSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UCombatSessionSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UCombatSessionSubsystem::HandleTravelFailure);
	}
}

void UCombatSessionSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	Super::Deinitialize();
}

bool UCombatSessionSubsystem::NormalizeAddress(const FString& Address, FString& OutAddress)
{
	const FString Trimmed = Address.TrimStartAndEnd();
	FString Host = Trimmed;
	FString Port;
	if (Trimmed.IsEmpty() || !Trimmed.Split(TEXT(":"), &Host, &Port, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
	{
		Host = Trimmed;
		Port.Reset();
	}
	if (Host.IsEmpty() || Host.Contains(TEXT(":")))
	{
		return false;
	}
	for (const TCHAR Character : Host)
	{
		if (!FChar::IsAlnum(Character) && Character != TEXT('.') && Character != TEXT('-') && Character != TEXT('_'))
		{
			return false;
		}
	}
	if (Trimmed.Contains(TEXT(":")))
	{
		if (Port.IsEmpty() || !Port.IsNumeric() || Port.Contains(TEXT(".")) || Port.Contains(TEXT("-")))
		{
			return false;
		}
		const int64 PortNumber = FCString::Atoi64(*Port);
		if (PortNumber < 1 || PortNumber > 65535)
		{
			return false;
		}
		OutAddress = FString::Printf(TEXT("%s:%lld"), *Host, PortNumber);
		return true;
	}
	OutAddress = Host;
	return true;
}

FString UCombatSessionSubsystem::MakeHostURL(const TSoftObjectPtr<UWorld>& Map)
{
	const FString PackageName = Map.ToSoftObjectPath().GetLongPackageName();
	return PackageName.IsEmpty() ? FString() : PackageName + TEXT("?listen");
}

bool UCombatSessionSubsystem::HostGame(APlayerController* Host)
{
	UWorld* World = Host ? Host->GetWorld() : nullptr;
	const FString URL = MakeHostURL(GetDefault<UCombatSessionSettings>()->HostMap);
	if (!World || !GEngine)
	{
		return false;
	}
	if (URL.IsEmpty())
	{
		ReportFailure(LOCTEXT("NoHostMap", "Project Settings > Combat Session > Host Map이 비어 있습니다."));
		return false;
	}
	ClearLastFailure();
	GEngine->SetClientTravel(World, *URL, TRAVEL_Absolute);
	return true;
}

bool UCombatSessionSubsystem::JoinGame(APlayerController* Joiner, const FString& Address)
{
	FString Normalized;
	if (!Joiner || !NormalizeAddress(Address, Normalized))
	{
		return false;
	}
	ClearLastFailure();
	Joiner->ClientTravel(Normalized, TRAVEL_Absolute);
	return true;
}

void UCombatSessionSubsystem::ReturnToMainMenu(APlayerController* Player)
{
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	if (World->GetNetMode() != NM_Client)
	{
		if (AGameModeBase* GameMode = World->GetAuthGameMode(); GameMode && GameMode->GameSession)
		{
			// 원격 클라이언트에게 "호스트가 나갔다"를 보낸 뒤 로컬 플레이어를 메인 메뉴로 보낸다.
			GameMode->ReturnToMainMenuHost();
			return;
		}
	}
	Player->ClientReturnToMainMenuWithTextReason(FText::GetEmpty());
}

void UCombatSessionSubsystem::QuitGame(APlayerController* Player)
{
	if (Player)
	{
		UKismetSystemLibrary::QuitGame(Player, Player, EQuitPreference::Quit, false);
	}
}

void UCombatSessionSubsystem::ClearLastFailure()
{
	LastFailure = FText::GetEmpty();
}

void UCombatSessionSubsystem::ReportFailure(const FText& Reason)
{
	if (Reason.IsEmpty())
	{
		return;
	}
	LastFailure = Reason;
	OnFailure.Broadcast(LastFailure);
}

bool UCombatSessionSubsystem::IsOurWorld(const UWorld* World) const
{
	// GEngine 델리게이트는 PIE 인스턴스 전체에 한 번씩 오므로 자기 GameInstance의 월드만 받는다.
	return !World || World->GetGameInstance() == GetGameInstance();
}

void UCombatSessionSubsystem::HandleNetworkFailure(
	UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Message)
{
	// 서버 쪽 드라이버의 실패(클라이언트 하나가 끊긴 것)는 메뉴에 띄울 일이 아니다.
	if (!IsOurWorld(World) || (NetDriver && !NetDriver->ServerConnection))
	{
		return;
	}
	const FText Detail = Message.IsEmpty() ? FText::FromString(ENetworkFailure::ToString(Type)) : FText::FromString(Message);
	ReportFailure(FText::Format(LOCTEXT("NetworkFailure", "서버와의 연결이 끊겼습니다. ({0})"), Detail));
}

void UCombatSessionSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Message)
{
	if (!IsOurWorld(World))
	{
		return;
	}
	const FText Detail = Message.IsEmpty() ? FText::FromString(ETravelFailure::ToString(Type)) : FText::FromString(Message);
	ReportFailure(FText::Format(LOCTEXT("TravelFailure", "맵 이동에 실패했습니다. ({0})"), Detail));
}

#undef LOCTEXT_NAMESPACE
