#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "CombatSessionSubsystem.generated.h"

class APlayerController;
class UNetDriver;
class UWorld;

// Project Settings > Game > Combat Session. 메인 메뉴의 호스트·참가가 쓰는 맵과 기본 주소.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Combat Session"))
class LATENCY_MULTICOMBAT_API UCombatSessionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// 호스트(리슨 서버)가 여는 전투 맵.
	UPROPERTY(Config, EditAnywhere, Category = "Host")
	TSoftObjectPtr<UWorld> HostMap;

	// 메인 메뉴 주소 칸의 첫 값. 포트를 생략하면 엔진 기본 포트(7777)로 접속한다.
	UPROPERTY(Config, EditAnywhere, Category = "Join")
	FString DefaultJoinAddress = TEXT("127.0.0.1");
};

DECLARE_MULTICAST_DELEGATE_OneParam(FCombatSessionFailure, const FText& /*Reason*/);

// 메뉴에서 쓰는 접속 흐름: 호스트, 참가, 메인 메뉴 복귀, 종료.
// Lyra의 CommonSessionSubsystem이 하는 일을 온라인 서브시스템 없이 직접 IP 접속으로 한다.
// 접속이 끊기거나 실패하면 엔진이 기본 맵(프런트엔드)으로 돌려보내고, 사유는 여기 남겨 메뉴가 보여 준다.
UCLASS()
class LATENCY_MULTICOMBAT_API UCombatSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 설정된 전투 맵을 리슨 서버로 연다.
	bool HostGame(APlayerController* Host);
	// Address는 NormalizeAddress를 통과해야 한다.
	bool JoinGame(APlayerController* Joiner, const FString& Address);
	// 호스트면 접속한 클라이언트도 함께 메인 메뉴로 보낸다.
	void ReturnToMainMenu(APlayerController* Player);
	void QuitGame(APlayerController* Player);

	// "host" 또는 "host:port"만 받는다. 공백, URL 옵션(?, #), 경로, 범위를 벗어난 포트는 거부한다.
	static bool NormalizeAddress(const FString& Address, FString& OutAddress);
	static FString MakeHostURL(const TSoftObjectPtr<UWorld>& Map);

	const FText& GetLastFailure() const { return LastFailure; }
	void ClearLastFailure();
	// 접속 실패·끊김·메인 메뉴 복귀 사유. 같은 GameInstance의 월드에서 난 것만 보고한다.
	void ReportFailure(const FText& Reason);
	FCombatSessionFailure OnFailure;

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Message);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Message);
	bool IsOurWorld(const UWorld* World) const;

	FText LastFailure;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
