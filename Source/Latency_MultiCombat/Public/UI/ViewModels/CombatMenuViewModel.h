#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "CombatMenuViewModel.generated.h"

class APlayerController;
class ULocalPlayer;
class UCombatSessionSubsystem;

// 메인 메뉴와 게임 메뉴(Esc)의 표시 상태와 명령. 로컬 플레이어마다 하나이며 맵을 옮겨도 유지된다
// (입력한 서버 주소와 마지막 접속 실패 사유를 메인 메뉴로 돌아와서도 보여 주기 위해서다).
// 버튼은 이 VM의 명령만 호출하고, 실제 접속·종료는 UCombatSessionSubsystem이 한다.
UCLASS(BlueprintType, DisplayName = "Combat Menu Viewmodel")
class LATENCY_MULTICOMBAT_API UCombatMenuViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	// Session의 접속 실패 알림을 받아 StatusText에 띄운다. 둘 다 nullptr이어도 된다(테스트).
	void Initialize(ULocalPlayer* InLocalPlayer, UCombatSessionSubsystem* InSession);
	// 새 맵에서 메뉴를 다시 열 때 이전 접속 시도의 대기 상태를 푼다.
	void HandleWorldChanged();

	// --- 명령 ---
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void HostGame();
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void JoinGame();
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void SetServerAddress(const FText& InAddress);
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void ResumeGame();
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void RequestReturnToMainMenu();
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void RequestQuit();
	// 설정 화면(Project Settings > Combat UI > Options Class)을 Modal 레이어에 올린다. 메인 메뉴·게임 메뉴 공용.
	UFUNCTION(BlueprintCallable, Category = "Menu|Commands")
	void OpenOptions();

	// --- 설정 (UCombatUserSettings) ---
	// 바로 적용하고, 파일에는 SaveOptions에서 쓴다(슬라이더를 끄는 동안 매번 파일을 쓰지 않기 위해서다).
	UFUNCTION(BlueprintCallable, Category = "Menu|Options")
	void SetMouseSensitivity(float InSensitivity);
	// 설정 화면을 닫거나 슬라이더를 놓을 때 부른다.
	UFUNCTION(BlueprintCallable, Category = "Menu|Options")
	void SaveOptions();
	// 저장된 설정을 다시 읽어 표시 값을 맞춘다. 설정 화면을 열 때마다 부른다.
	void RefreshOptions();

	const FText& GetServerAddressText() const { return ServerAddress; }
	const FText& GetStatusText() const { return StatusText; }
	bool CanJoin() const { return bCanJoin; }
	bool IsBusy() const { return bBusy; }
	float GetMouseSensitivity() const { return MouseSensitivity; }
	const FText& GetMouseSensitivityText() const { return MouseSensitivityText; }

private:
	APlayerController* GetPlayerController() const;
	void SetStatus(const FText& InStatus);
	void SetBusy(bool bInBusy);
	void UpdateCanJoin();
	void ShowMouseSensitivity(float InSensitivity);

	TWeakObjectPtr<ULocalPlayer> LocalPlayer;

	// 메인 메뉴 주소 칸. "host" 또는 "host:port".
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu", meta = (AllowPrivateAccess = "true"))
	FText ServerAddress;
	// 접속 중, 실패 사유처럼 메뉴 아래에 한 줄로 보여 줄 안내. 비어 있으면 숨긴다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu", meta = (AllowPrivateAccess = "true"))
	FText StatusText;
	// 맵 이동을 요청해 응답을 기다리는 중. 이때는 다른 명령을 막는다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu", meta = (AllowPrivateAccess = "true"))
	bool bBusy = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu", meta = (AllowPrivateAccess = "true"))
	bool bCanHost = true;
	// 대기 중이 아니고 주소 형식이 맞을 때만 true.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu", meta = (AllowPrivateAccess = "true"))
	bool bCanJoin = false;
	// 마우스 시점 회전 배율(1 = 기본).
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu|Options", meta = (AllowPrivateAccess = "true"))
	float MouseSensitivity = 1.f;
	// 슬라이더 옆에 보이는 값("1.00").
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Menu|Options", meta = (AllowPrivateAccess = "true"))
	FText MouseSensitivityText;
};
