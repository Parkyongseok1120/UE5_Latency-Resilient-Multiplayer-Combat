#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Widgets/CombatConfirmationDialog.h"
#include "UI/Widgets/CombatRootLayout.h"
#include "CombatUIManagerSubsystem.generated.h"

class APlayerController;
class UCommonActivatableWidget;
class UCombatMenuViewModel;
class ULocalPlayer;
class UWorld;

USTRUCT()
struct FCombatPlayerUI
{
	GENERATED_BODY()

	TWeakObjectPtr<ULocalPlayer> LocalPlayer;
	// 루트 레이아웃을 만든 PlayerController와 월드. 둘 중 하나가 바뀌면 새로 만든다.
	TWeakObjectPtr<const APlayerController> Owner;
	TWeakObjectPtr<UWorld> World;

	UPROPERTY(Transient)
	TObjectPtr<UCombatRootLayout> RootLayout;

	UPROPERTY(Transient)
	TObjectPtr<UCombatMenuViewModel> MenuViewModel;
};

// 로컬 플레이어마다 UI 루트 레이아웃(Game/Menu/Modal 레이어 스택) 하나를 둔다.
// Lyra의 GameUIManagerSubsystem + GameUIPolicy와 같은 역할이다. 화면은 이 서브시스템으로 레이어에 올리고,
// 어디서도 AddToViewport를 직접 부르지 않는다. 어떤 WBP를 쓸지는 Project Settings > Combat UI에서 정한다.
//
// 루트 레이아웃은 월드마다 새로 만들고 월드가 정리될 때 버린다. 이전 맵의 HUD 위젯이
// 레이어에 남아 그 월드를 붙잡지 않게 하기 위해서다. 메뉴 ViewModel은 GameInstance와 수명이 같다.
UCLASS()
class LATENCY_MULTICOMBAT_API UCombatUIManagerSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UCombatUIManagerSubsystem* Get(const UObject* WorldContextObject);
	// WBP의 Viewmodel Resolver가 HUD에 없는 ViewModel(메뉴)을 찾을 때 쓴다.
	static UObject* FindViewModelForPlayer(const APlayerController* PlayerController, const UClass* ViewModelClass);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 없으면 만든다. 렌더링하지 않는 실행(서버, nullrhi, 자동화 테스트)에서는 nullptr.
	UCombatRootLayout* GetRootLayout(const APlayerController* PlayerController);

	UCommonActivatableWidget* PushContentToLayer(
		const APlayerController* PlayerController, ECombatUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	// 소프트 클래스를 비동기로 읽어 올린다. 읽는 동안 그 플레이어의 UI 입력을 잠시 막아 같은 화면이 두 번 열리지 않게 한다.
	void PushStreamedContentToLayer(const APlayerController* PlayerController, ECombatUILayer Layer,
		TSoftClassPtr<UCommonActivatableWidget> WidgetClass, TFunction<void(UCommonActivatableWidget*)> OnPushed = nullptr);

	// Modal 레이어에 확인 창을 올린다. 창을 띄울 수 없으면(창 클래스 없음, 렌더링 없음) 바로 취소로 알린다.
	void ShowConfirmation(const APlayerController* PlayerController, const FText& Title, const FText& Body,
		const FText& ConfirmLabel, FCombatDialogResult OnResult);

	UCombatMenuViewModel* GetMenuViewModel(ULocalPlayer* LocalPlayer);

private:
	FCombatPlayerUI& FindOrAddPlayer(ULocalPlayer* LocalPlayer);
	void ReleaseLayout(FCombatPlayerUI& Player);
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
	FName SuspendInput(ULocalPlayer* LocalPlayer);
	void ResumeInput(ULocalPlayer* LocalPlayer, FName Token);

	UPROPERTY(Transient)
	TArray<FCombatPlayerUI> Players;

	FDelegateHandle WorldCleanupHandle;
	int32 InputSuspensions = 0;
};
