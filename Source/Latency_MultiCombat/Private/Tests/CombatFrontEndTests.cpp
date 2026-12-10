#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "CombatTestWorld.h"
#include "Camera/CameraActor.h"
#include "CombatFrontEndGameMode.h"
#include "CombatMenuCharacter.h"
#include "CombatPlayerController.h"
#include "CommonActivatableWidget.h"
#include "CombatSessionSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Level.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatMenuViewModel.h"
#include "UI/Widgets/CombatConfirmationDialog.h"
#include "UI/Widgets/CombatMenuScreenWidgets.h"

namespace CombatFrontEndTests
{
	// 프런트엔드 게임 모드로 띄운 빈 월드.
	struct FFrontEndWorld
	{
		UWorld* World;
		UGameInstance* GameInstance;
		FFrontEndWorld()
		{
			GameInstance = NewObject<UGameInstance>(GEngine);
			GameInstance->InitializeStandalone();
			World = GameInstance->GetWorld();
			const FURL URL(
				nullptr, TEXT("/Engine/Maps/Entry?game=/Script/Latency_MultiCombat.CombatFrontEndGameMode"), TRAVEL_Absolute);
			World->SetGameMode(URL);
			World->InitializeActorsForPlay(URL);
			World->BeginPlay();
		}
		~FFrontEndWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			GameInstance->Shutdown();
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	};
}

// 메뉴 주소 칸에서 받을 값만 ClientTravel에 넘기는지 확인한다(URL 옵션·맵 경로 주입 차단).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatSessionAddressTest, "LatencyCombat.FrontEnd.SessionAddress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatSessionAddressTest::RunTest(const FString& Parameters)
{
	const TPair<const TCHAR*, const TCHAR*> Valid[] = {{TEXT("127.0.0.1"), TEXT("127.0.0.1")},
		{TEXT("  127.0.0.1:7777 "), TEXT("127.0.0.1:7777")}, {TEXT("my-host.local:7778"), TEXT("my-host.local:7778")},
		{TEXT("localhost"), TEXT("localhost")}};
	for (const TPair<const TCHAR*, const TCHAR*>& Case : Valid)
	{
		FString Normalized;
		TestTrue(FString::Printf(TEXT("accepts '%s'"), Case.Key), UCombatSessionSubsystem::NormalizeAddress(Case.Key, Normalized));
		TestEqual(FString::Printf(TEXT("normalizes '%s'"), Case.Key), Normalized, FString(Case.Value));
	}
	const TCHAR* Invalid[] = {TEXT(""), TEXT("   "), TEXT("127.0.0.1:"), TEXT(":7777"), TEXT("127.0.0.1:0"),
		TEXT("127.0.0.1:65536"), TEXT("127.0.0.1:-1"), TEXT("127.0.0.1:77x"), TEXT("a b"), TEXT("host?listen"),
		TEXT("host/Game/Level/Map"), TEXT("::1"), TEXT("host#1")};
	for (const TCHAR* Address : Invalid)
	{
		FString Normalized;
		TestFalse(FString::Printf(TEXT("rejects '%s'"), Address), UCombatSessionSubsystem::NormalizeAddress(Address, Normalized));
	}
	TestEqual(TEXT("host URL opens the map as a listen server"),
		UCombatSessionSubsystem::MakeHostURL(TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/FPSBaseline.FPSBaseline")))),
		FString(TEXT("/Game/Level/FPSBaseline?listen")));
	TestTrue(TEXT("no host map, no URL"), UCombatSessionSubsystem::MakeHostURL(TSoftObjectPtr<UWorld>()).IsEmpty());
	return true;
}

// 메뉴 VM: 주소 검증·대기 상태·접속 실패 표시가 위젯 없이 동작하는지 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMenuViewModelTest, "LatencyCombat.FrontEnd.MenuViewModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatMenuViewModelTest::RunTest(const FString& Parameters)
{
	CombatFrontEndTests::FFrontEndWorld Fixture;
	UCombatSessionSubsystem* Session = Fixture.GameInstance->GetSubsystem<UCombatSessionSubsystem>();
	UCombatUIManagerSubsystem* UI = Fixture.GameInstance->GetSubsystem<UCombatUIManagerSubsystem>();
	if (!TestNotNull(TEXT("session subsystem"), Session) || !TestNotNull(TEXT("UI manager"), UI))
	{
		return false;
	}
	UCombatMenuViewModel* Menu = NewObject<UCombatMenuViewModel>(Fixture.GameInstance);
	Menu->Initialize(nullptr, Session);
	TestEqual(TEXT("address starts from settings"), Menu->GetServerAddressText().ToString(),
		GetDefault<UCombatSessionSettings>()->DefaultJoinAddress);
	TestTrue(TEXT("default address can join"), Menu->CanJoin());

	int32 CanJoinEvents = 0;
	Menu->AddFieldValueChangedDelegate(UCombatMenuViewModel::FFieldNotificationClassDescriptor::bCanJoin,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
			[&CanJoinEvents](UObject*, UE::FieldNotification::FFieldId) { ++CanJoinEvents; }));
	Menu->SetServerAddress(FText::FromString(TEXT("bad host")));
	TestFalse(TEXT("malformed address disables join"), Menu->CanJoin());
	Menu->SetServerAddress(FText::FromString(TEXT("10.0.0.2:7777")));
	TestTrue(TEXT("valid address enables join"), Menu->CanJoin());
	TestEqual(TEXT("bCanJoin notifies on each change"), CanJoinEvents, 2);

	// 플레이어가 없으면 명령은 아무 일도 하지 않고 대기 상태로 빠지지 않는다.
	Menu->JoinGame();
	Menu->HostGame();
	TestFalse(TEXT("commands without a player stay idle"), Menu->IsBusy());

	Session->ReportFailure(FText::FromString(TEXT("connection lost")));
	TestEqual(TEXT("session failure is shown"), Menu->GetStatusText().ToString(), FString(TEXT("connection lost")));
	TestFalse(TEXT("failure clears busy"), Menu->IsBusy());

	// 렌더링하지 않는 실행에서는 루트 레이아웃·확인 창을 만들지 않고 취소로 끝난다.
	TestNull(TEXT("no root layout without a player"), UI->GetRootLayout(nullptr));
	int32 Results = 0;
	bool bConfirmed = true;
	UI->ShowConfirmation(nullptr, FText::GetEmpty(), FText::GetEmpty(), FText::GetEmpty(),
		FCombatDialogResult::CreateLambda([&](bool bResult)
		{
			++Results;
			bConfirmed = bResult;
		}));
	TestEqual(TEXT("unshowable dialog answers once"), Results, 1);
	TestFalse(TEXT("unshowable dialog cancels"), bConfirmed);
	return true;
}

// 프런트엔드 게임 모드는 폰을 만들지 않고 메뉴 HUD만 쓴다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFrontEndGameModeTest, "LatencyCombat.FrontEnd.GameModeHasNoPawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatFrontEndGameModeTest::RunTest(const FString& Parameters)
{
	CombatFrontEndTests::FFrontEndWorld Fixture;
	ACombatFrontEndGameMode* GameMode = Cast<ACombatFrontEndGameMode>(Fixture.World->GetAuthGameMode());
	if (!TestNotNull(TEXT("front-end game mode"), GameMode))
	{
		return false;
	}
	TestTrue(TEXT("menu HUD"), GameMode->HUDClass == ACombatFrontEndHUD::StaticClass());
	TestNull(TEXT("no default pawn"), GameMode->DefaultPawnClass.Get());
	APlayerController* PC = Fixture.World->SpawnActor<APlayerController>();
	PC->SetAsLocalPlayerController();
	GameMode->HandleStartingNewPlayer(PC);
	PC->ClientSetHUD(ACombatFrontEndHUD::StaticClass());
	++GFrameCounter;
	Fixture.World->Tick(LEVELTICK_All, 0.05f);
	TestNull(TEXT("starting a player spawns no pawn"), PC->GetPawn());
	TestTrue(TEXT("menu HUD spawned"), Cast<ACombatFrontEndHUD>(PC->GetHUD()) != nullptr);
	return true;
}

// 생성기로 만든 프런트엔드 맵·메뉴 WBP와 설정이 서로 맞물리는지 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFrontEndContentTest, "LatencyCombat.FrontEnd.GeneratedContent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatFrontEndContentTest::RunTest(const FString& Parameters)
{
	FString GameDefaultMap;
	GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GameDefaultMap"), GameDefaultMap, GEngineIni);
	TestEqual(TEXT("game starts in the front end"), GameDefaultMap, FString(TEXT("/Game/Level/L_FrontEnd")));
	const UCombatUISettings* UISettings = GetDefault<UCombatUISettings>();
	const UClass* MainMenu = UISettings->MainMenuClass.LoadSynchronous();
	const UClass* GameMenu = UISettings->GameMenuClass.LoadSynchronous();
	const UClass* Dialog = UISettings->ConfirmationDialogClass.LoadSynchronous();
	TestTrue(TEXT("main menu WBP"), MainMenu && MainMenu->IsChildOf<UCombatMainMenuWidget>());
	TestTrue(TEXT("game menu WBP"), GameMenu && GameMenu->IsChildOf<UCombatGameMenuWidget>());
	TestTrue(TEXT("confirmation dialog WBP"), Dialog && Dialog->IsChildOf<UCombatConfirmationDialog>());
	const FString HostPackage = GetDefault<UCombatSessionSettings>()->HostMap.ToSoftObjectPath().GetLongPackageName();
	TestTrue(TEXT("host map exists"), !HostPackage.IsEmpty() && FPackageName::DoesPackageExist(HostPackage));

	const UWorld* FrontEnd = LoadObject<UWorld>(nullptr, TEXT("/Game/Level/L_FrontEnd.L_FrontEnd"));
	if (!TestNotNull(TEXT("front-end map"), FrontEnd) || !TestNotNull(TEXT("persistent level"), FrontEnd->PersistentLevel.Get()))
	{
		return false;
	}
	const AWorldSettings* WorldSettings = FrontEnd->PersistentLevel->GetWorldSettings();
	TestTrue(TEXT("front-end GameMode override"),
		WorldSettings && WorldSettings->DefaultGameMode == ACombatFrontEndGameMode::StaticClass());
	const ACombatMenuCharacter* Character = nullptr;
	const ACameraActor* Camera = nullptr;
	for (const AActor* Actor : FrontEnd->PersistentLevel->Actors)
	{
		Character = Character ? Character : Cast<ACombatMenuCharacter>(Actor);
		Camera = Camera ? Camera : Cast<ACameraActor>(Actor);
	}
	TestTrue(TEXT("menu character shows a mesh"), Character && Character->Body->GetSkeletalMeshAsset());
	TestTrue(TEXT("menu camera activates for player 0"), Camera && Camera->GetAutoActivatePlayerIndex() == 0);
	return true;
}

namespace CombatFrontEndFlow
{
	UWorld* GameWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	APlayerController* Player()
	{
		UWorld* World = GameWorld();
		return World ? World->GetFirstPlayerController() : nullptr;
	}

	bool OnMap(const TCHAR* MapName)
	{
		const UWorld* World = GameWorld();
		return World && World->HasBegunPlay() && World->GetMapName().Contains(MapName);
	}

	UCombatMenuViewModel* Menu()
	{
		APlayerController* PC = Player();
		UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
		return UI && PC ? UI->GetMenuViewModel(PC->GetLocalPlayer()) : nullptr;
	}

	// 레이어 스택 맨 위(활성) 화면.
	UCommonActivatableWidget* ActiveOn(ECombatUILayer Layer)
	{
		APlayerController* PC = Player();
		UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
		UCombatRootLayout* Root = UI && PC ? UI->GetRootLayout(PC) : nullptr;
		UCommonActivatableWidgetStack* Stack = Root ? Root->GetLayerStack(Layer) : nullptr;
		return Stack ? Stack->GetActiveWidget() : nullptr;
	}
}

// 실제 렌더링하는 -game 실행에서 메뉴 흐름 전체를 지나가며 단계마다 화면을 남긴다.
// 메인 메뉴 → 종료 확인 취소 → 호스트 → 전투 HUD → Esc 게임 메뉴 → 나가기 확인 → 메인 메뉴 복귀.
// 실행: UnrealEditor.exe Latency_MultiCombat.uproject -game -windowed -ResX=1600 -ResY=900
//       "-ExecCmds=Automation RunTests LatencyCombat.FrontEnd.RenderedMenuFlow;Quit" "-TestExit=Automation Test Queue Empty"
// 화면: Saved/CombatPresentation/FrontEnd/*.png. 에디터·nullrhi 실행에서는 아무것도 하지 않는다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatRenderedMenuFlowTest, "LatencyCombat.FrontEnd.RenderedMenuFlow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FCombatRenderedMenuFlowTest::RunTest(const FString& Parameters)
{
	using namespace CombatFrontEndFlow;
	if (GIsEditor || !FApp::CanEverRender())
	{
		AddInfo(TEXT("렌더링하는 -game 실행에서만 동작합니다."));
		return true;
	}
	struct FFlowState
	{
		double StepStart = 0.0;
		bool bFailed = false;
		FString ShotDir = FPaths::ProjectSavedDir() / TEXT("CombatPresentation/FrontEnd");
	};
	const TSharedRef<FFlowState> State = MakeShared<FFlowState>();

	auto WaitFor = [this, State](const TCHAR* Label, double TimeoutSeconds, TFunction<bool()> Condition)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Label, TimeoutSeconds, Condition]()
		{
			if (State->bFailed)
			{
				return true;
			}
			const double Now = FPlatformTime::Seconds();
			State->StepStart = State->StepStart > 0.0 ? State->StepStart : Now;
			if (Condition())
			{
				State->StepStart = 0.0;
				return true;
			}
			if (Now - State->StepStart > TimeoutSeconds)
			{
				AddError(FString::Printf(TEXT("시간 초과: %s"), Label));
				State->bFailed = true;
				State->StepStart = 0.0;
				return true;
			}
			return false;
		}));
	};
	auto Settle = [WaitFor](double Seconds)
	{
		TSharedRef<double> Until = MakeShared<double>(0.0);
		WaitFor(TEXT("settle"), Seconds + 5.0, [Until, Seconds]()
		{
			*Until = *Until > 0.0 ? *Until : FPlatformTime::Seconds() + Seconds;
			return FPlatformTime::Seconds() >= *Until;
		});
	};
	auto Do = [State](TFunction<void()> Action)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([State, Action]()
		{
			if (!State->bFailed)
			{
				Action();
			}
			return true;
		}));
	};
	auto Shot = [Do, Settle, State](const TCHAR* Name)
	{
		Settle(1.5);
		Do([State, Name]() { FScreenshotRequest::RequestScreenshot(State->ShotDir / Name + TEXT(".png"), true, false); });
		Settle(1.0);
	};

	WaitFor(TEXT("프런트엔드 메인 메뉴"), 60.0, []() { return OnMap(TEXT("L_FrontEnd")) && Cast<UCombatMainMenuWidget>(ActiveOn(ECombatUILayer::Menu)); });
	Shot(TEXT("01_MainMenu"));

	Do([]() { Menu()->RequestQuit(); });
	WaitFor(TEXT("종료 확인 창"), 10.0, []() { return Cast<UCombatConfirmationDialog>(ActiveOn(ECombatUILayer::Modal)) != nullptr; });
	Shot(TEXT("02_ConfirmQuit"));
	Do([]() { Cast<UCombatConfirmationDialog>(ActiveOn(ECombatUILayer::Modal))->Cancel(); });
	WaitFor(TEXT("종료 취소 후 메인 메뉴"), 10.0, []()
	{
		return !ActiveOn(ECombatUILayer::Modal) && Cast<UCombatMainMenuWidget>(ActiveOn(ECombatUILayer::Menu));
	});

	Do([]() { Menu()->HostGame(); });
	const FString HostMapName = GetDefault<UCombatSessionSettings>()->HostMap.ToSoftObjectPath().GetAssetName();
	WaitFor(TEXT("호스트한 전투 맵과 HUD"), 120.0, [HostMapName]()
	{
		const UWorld* World = GameWorld();
		return OnMap(*HostMapName) && World->GetNetMode() == NM_ListenServer && ActiveOn(ECombatUILayer::Game) &&
			Player() && Player()->GetPawn();
	});
	Shot(TEXT("03_InGame"));

	Do([]() { CastChecked<ACombatPlayerController>(Player())->OpenGameMenu(); });
	WaitFor(TEXT("Esc 게임 메뉴"), 10.0, []() { return Cast<UCombatGameMenuWidget>(ActiveOn(ECombatUILayer::Menu)) != nullptr; });
	Do([this]() { TestTrue(TEXT("game menu blocks combat input"), CastChecked<ACombatPlayerController>(Player())->IsCombatInputBlockedByUI()); });
	Shot(TEXT("04_GameMenu"));

	Do([]() { Menu()->RequestReturnToMainMenu(); });
	WaitFor(TEXT("나가기 확인 창"), 10.0, []() { return Cast<UCombatConfirmationDialog>(ActiveOn(ECombatUILayer::Modal)) != nullptr; });
	Shot(TEXT("05_ConfirmLeave"));
	Do([]() { Cast<UCombatConfirmationDialog>(ActiveOn(ECombatUILayer::Modal))->Confirm(); });

	WaitFor(TEXT("메인 메뉴 복귀"), 60.0, []() { return OnMap(TEXT("L_FrontEnd")) && Cast<UCombatMainMenuWidget>(ActiveOn(ECombatUILayer::Menu)); });
	Do([this]()
	{
		TestFalse(TEXT("menu is not stuck busy after returning"), Menu()->IsBusy());
		TestTrue(TEXT("no leftover dialog"), ActiveOn(ECombatUILayer::Modal) == nullptr);
	});
	Shot(TEXT("06_BackToMainMenu"));
	return true;
}

#endif
