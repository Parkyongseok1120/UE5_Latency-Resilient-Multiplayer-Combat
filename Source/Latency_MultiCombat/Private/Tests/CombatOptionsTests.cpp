#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CombatPlayerController.h"
#include "CombatSessionSubsystem.h"
#include "CombatUserSettings.h"
#include "CommonTextBlock.h"
#include "Components/Slider.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UnrealClient.h"
#include "UI/CombatUIManagerSubsystem.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatMenuViewModel.h"
#include "UI/Widgets/CombatMenuScreenWidgets.h"
#include "UI/Widgets/CombatOptionsWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include <limits>

// 감도 값 정리와 메뉴 VM의 설정 명령. 파일에는 쓰지 않고 끝나면 원래 값으로 되돌린다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMouseSensitivityTest, "LatencyCombat.Input.MouseSensitivity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatMouseSensitivityTest::RunTest(const FString& Parameters)
{
	UCombatUserSettings& Settings = UCombatUserSettings::Get();
	const float Original = Settings.GetMouseSensitivity();
	ON_SCOPE_EXIT { Settings.SetMouseSensitivity(Original); };

	const TPair<float, float> Cases[] = {{1.f, 1.f}, {1.234f, 1.23f}, {0.f, 0.1f}, {-3.f, 0.1f}, {99.f, 10.f},
		{std::numeric_limits<float>::quiet_NaN(), 1.f}, {std::numeric_limits<float>::infinity(), 1.f}};
	for (const TPair<float, float>& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("sanitizes %f"), Case.Key), UCombatUserSettings::SanitizeMouseSensitivity(Case.Key),
			Case.Value, 0.0001f);
	}

	Settings.SetMouseSensitivity(1.f);
	UCombatMenuViewModel* Menu = NewObject<UCombatMenuViewModel>();
	Menu->Initialize(nullptr, nullptr);
	TestEqual(TEXT("VM starts from the saved setting"), Menu->GetMouseSensitivity(), 1.f);
	TestEqual(TEXT("value text"), Menu->GetMouseSensitivityText().ToString(), FString(TEXT("1.00")));

	int32 TextEvents = 0;
	Menu->AddFieldValueChangedDelegate(UCombatMenuViewModel::FFieldNotificationClassDescriptor::MouseSensitivityText,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
			[&TextEvents](UObject*, UE::FieldNotification::FFieldId) { ++TextEvents; }));
	Menu->SetMouseSensitivity(2.5f);
	TestEqual(TEXT("command applies to the setting"), Settings.GetMouseSensitivity(), 2.5f);
	TestEqual(TEXT("VM value"), Menu->GetMouseSensitivity(), 2.5f);
	TestEqual(TEXT("VM text"), Menu->GetMouseSensitivityText().ToString(), FString(TEXT("2.50")));
	TestEqual(TEXT("text notifies once per change"), TextEvents, 1);
	Menu->SetMouseSensitivity(2.5f);
	TestEqual(TEXT("same value does not notify"), TextEvents, 1);
	Menu->SetMouseSensitivity(50.f);
	TestEqual(TEXT("VM shows the clamped value"), Menu->GetMouseSensitivityText().ToString(), FString(TEXT("10.00")));

	Settings.SetMouseSensitivity(0.5f);
	Menu->RefreshOptions();
	TestEqual(TEXT("refresh picks up the stored value"), Menu->GetMouseSensitivityText().ToString(), FString(TEXT("0.50")));

	// 플레이어가 없으면 설정 화면을 열지 않는다(크래시 없이 무시).
	Menu->OpenOptions();
	return true;
}

namespace CombatOptionsTests
{
	UWidget* FindInTree(const UClass* Class, FName Name)
	{
		const UWidgetBlueprintGeneratedClass* Generated = Cast<UWidgetBlueprintGeneratedClass>(Class);
		const UWidgetTree* Tree = Generated ? Generated->GetWidgetTreeArchetype() : nullptr;
		return Tree ? Tree->FindWidget(Name) : nullptr;
	}
}

// 생성기로 만든 설정 WBP와 메뉴의 "설정" 버튼이 설정에 연결돼 있는지 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatOptionsContentTest, "LatencyCombat.FrontEnd.OptionsContent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatOptionsContentTest::RunTest(const FString& Parameters)
{
	using namespace CombatOptionsTests;
	const UCombatUISettings* UISettings = GetDefault<UCombatUISettings>();
	const UClass* Options = UISettings->OptionsClass.LoadSynchronous();
	if (!TestTrue(TEXT("options WBP"), Options && Options->IsChildOf<UCombatOptionsWidget>()))
	{
		return false;
	}
	const USlider* Slider = Cast<USlider>(FindInTree(Options, TEXT("Slider_MouseSensitivity")));
	if (TestNotNull(TEXT("sensitivity slider"), Slider))
	{
		TestEqual(TEXT("slider min"), Slider->GetMinValue(), UCombatUserSettings::MinMouseSensitivity);
		TestEqual(TEXT("slider max"), Slider->GetMaxValue(), UCombatUserSettings::MaxMouseSensitivity);
		TestEqual(TEXT("slider step"), Slider->GetStepSize(), UCombatUserSettings::MouseSensitivityStep);
		TestFalse(TEXT("arrow keys adjust without a controller lock"), Slider->RequiresControllerLock);
		TestFalse(TEXT("dragging is continuous"), Slider->MouseUsesStep);
	}
	TestTrue(TEXT("value text"), Cast<UCommonTextBlock>(FindInTree(Options, TEXT("Text_MouseSensitivityValue"))) != nullptr);
	TestNotNull(TEXT("back button"), FindInTree(Options, TEXT("Btn_Back")));
	TestNotNull(TEXT("main menu has an options button"), FindInTree(UISettings->MainMenuClass.LoadSynchronous(), TEXT("Btn_Options")));
	TestNotNull(TEXT("game menu has an options button"), FindInTree(UISettings->GameMenuClass.LoadSynchronous(), TEXT("Btn_Options")));
	return true;
}

namespace CombatOptionsFlow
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

	bool OnMap(const FString& MapName)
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

	UCommonActivatableWidget* ActiveOn(ECombatUILayer Layer)
	{
		APlayerController* PC = Player();
		UCombatUIManagerSubsystem* UI = UCombatUIManagerSubsystem::Get(PC);
		UCombatRootLayout* Root = UI && PC ? UI->GetRootLayout(PC) : nullptr;
		UCommonActivatableWidgetStack* Stack = Root ? Root->GetLayerStack(Layer) : nullptr;
		return Stack ? Stack->GetActiveWidget() : nullptr;
	}

	UCommonActivatableWidget* ActiveMenu()
	{
		return ActiveOn(ECombatUILayer::Menu);
	}

	UCombatOptionsWidget* ActiveOptions()
	{
		return Cast<UCombatOptionsWidget>(ActiveOn(ECombatUILayer::Modal));
	}

	FString ShownValue(const UCombatOptionsWidget* Options)
	{
		const UCommonTextBlock* Text = Options ? Cast<UCommonTextBlock>(Options->GetWidgetFromName(TEXT("Text_MouseSensitivityValue"))) : nullptr;
		return Text ? Text->GetText().ToString() : FString();
	}

	float SavedSensitivity()
	{
		float Value = -1.f;
		GConfig->GetFloat(*UCombatUserSettings::StaticClass()->GetPathName(), TEXT("MouseSensitivity"), Value, GGameUserSettingsIni);
		return Value;
	}

	// 실제 마우스처럼 Slate에 누르고 떼는 이벤트를 넣는다(슬라이더 가로 Fraction 위치). 진행 상황을 글로 돌려준다.
	FString ClickSlider(const USlider* Slider, float Fraction)
	{
		const TSharedPtr<SWidget> Widget = Slider ? Slider->GetCachedWidget() : nullptr;
		if (!Widget)
		{
			return TEXT("no slate slider");
		}
		const FGeometry& Geometry = Widget->GetTickSpaceGeometry();
		const FVector2D Size = FVector2D(Geometry.GetLocalSize());
		const FVector2D Screen = FVector2D(Geometry.LocalToAbsolute(FVector2D(Size.X * Fraction, Size.Y * 0.5)));
		FSlateApplication& App = FSlateApplication::Get();
		const bool bDown = App.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(FSlateApplication::CursorPointerIndex,
			Screen, Screen, TSet<FKey>({EKeys::LeftMouseButton}), EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		const bool bCaptured = Widget->HasMouseCapture();
		const bool bUp = App.ProcessMouseButtonUpEvent(FPointerEvent(FSlateApplication::CursorPointerIndex, Screen, Screen,
			TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		return FString::Printf(TEXT("at (%.0f, %.0f) size %.0fx%.0f: down handled %d, captured %d, up handled %d, still captured %d"),
			Screen.X, Screen.Y, Size.X, Size.Y, bDown, bCaptured, bUp, Widget->HasMouseCapture());
	}

	void PressKey(const FKey& Key)
	{
		FSlateApplication& App = FSlateApplication::Get();
		App.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
		App.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
	}

	// 마우스 가로 이동 한 번을 플레이어 입력으로 넣는다. 다음 PlayerTick에서 Look 액션으로 처리된다.
	void MoveMouseX(APlayerController* PC, float Delta)
	{
		FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
		PC->InputKey(FInputKeyEventArgs(Viewport, FInputDeviceId::CreateFromInternalId(0), EKeys::MouseX,
			Delta, 1.f / 60.f, 1, FPlatformTime::Cycles64()));
	}
}

// 실제 렌더링하는 -game 실행에서 설정 화면을 메인 메뉴와 게임 메뉴 양쪽에서 열고 감도를 바꿔 본다.
// 마우스 클릭·←/→ 키·Esc는 Slate 이벤트로 넣고, 바뀐 감도가 시점 회전에 곱해지는지도 잰다.
// 실행: UnrealEditor.exe Latency_MultiCombat.uproject -game -windowed -ResX=1600 -ResY=900
//       "-ExecCmds=Automation RunTests LatencyCombat.FrontEnd.RenderedOptions;Quit" "-TestExit=Automation Test Queue Empty"
// 화면: Saved/CombatPresentation/Options/*.png. 끝나면 GameUserSettings.ini의 감도를 원래 값으로 되돌린다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatRenderedOptionsTest, "LatencyCombat.FrontEnd.RenderedOptions",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FCombatRenderedOptionsTest::RunTest(const FString& Parameters)
{
	using namespace CombatOptionsFlow;
	if (GIsEditor || !FApp::CanEverRender())
	{
		AddInfo(TEXT("렌더링하는 -game 실행에서만 동작합니다."));
		return true;
	}
	struct FFlowState
	{
		double StepStart = 0.0;
		bool bFailed = false;
		FString ShotDir = FPaths::ProjectSavedDir() / TEXT("CombatPresentation/Options");
		float Original = 1.f;
		float Chosen = 0.f;
		float StartYaw = 0.f;
		float YawAtSensitivityOne = 0.f;
	};
	const TSharedRef<FFlowState> State = MakeShared<FFlowState>();
	State->Original = UCombatUserSettings::Get().GetMouseSensitivity();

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
		Settle(1.0);
		Do([State, Name]() { FScreenshotRequest::RequestScreenshot(State->ShotDir / Name + TEXT(".png"), true, false); });
		Settle(1.0);
	};
	auto Yaw = []() { return Player() ? static_cast<float>(Player()->GetControlRotation().Yaw) : 0.f; };

	WaitFor(TEXT("프런트엔드 메인 메뉴"), 60.0, []() { return OnMap(TEXT("L_FrontEnd")) && Cast<UCombatMainMenuWidget>(ActiveMenu()); });
	Shot(TEXT("01_MainMenu"));

	// 메인 메뉴 → 설정. 기본값에서 시작해 슬라이더 3/4 지점을 클릭하고 → 키로 한 칸 올린다.
	Do([]()
	{
		UCombatUserSettings::Get().SetMouseSensitivity(1.f);
		Menu()->OpenOptions();
	});
	WaitFor(TEXT("메인 메뉴에서 연 설정 화면"), 10.0, []() { return ActiveOptions() != nullptr; });
	Settle(0.5);
	Do([this]()
	{
		UCombatOptionsWidget* Options = ActiveOptions();
		TestEqual(TEXT("slider starts at the stored value"), Options->GetMouseSensitivitySlider()->GetValue(), 1.f);
		TestEqual(TEXT("value text starts at 1.00"), ShownValue(Options), FString(TEXT("1.00")));
		TestTrue(TEXT("menu shows the cursor"), Player()->ShouldShowMouseCursor());
		const FString Click = ClickSlider(Options->GetMouseSensitivitySlider(), 0.75f);
		AddInfo(TEXT("slider click: ") + Click);
		TestFalse(TEXT("slider releases the mouse on button up"), Click.EndsWith(TEXT("still captured 1")));
	});
	Settle(0.3);
	Do([this, State]()
	{
		UCombatOptionsWidget* Options = ActiveOptions();
		const float Clicked = UCombatUserSettings::Get().GetMouseSensitivity();
		constexpr float Min = UCombatUserSettings::MinMouseSensitivity;
		constexpr float Max = UCombatUserSettings::MaxMouseSensitivity;
		const float Expected = Min + (Max - Min) * 0.75f;
		TestTrue(FString::Printf(TEXT("click at 3/4 sets about %.2f (got %.2f)"), Expected, Clicked),
			FMath::Abs(Clicked - Expected) < (Max - Min) * 0.05f);
		TestEqual(TEXT("releasing the slider saves"), SavedSensitivity(), Clicked, 0.001f);
		TestEqual(TEXT("value text follows the slider"), ShownValue(Options), Menu()->GetMouseSensitivityText().ToString());
		State->Chosen = Clicked;
		PressKey(EKeys::Right);
	});
	Settle(0.3);
	Do([this, State]()
	{
		const float Stepped = UCombatUserSettings::Get().GetMouseSensitivity();
		TestEqual(TEXT("right arrow adds one step"), Stepped, State->Chosen + UCombatUserSettings::MouseSensitivityStep, 0.011f);
		State->Chosen = Stepped;
	});
	Shot(TEXT("02_OptionsFromMainMenu"));
	Do([]() { PressKey(EKeys::Escape); });
	WaitFor(TEXT("Esc로 메인 메뉴 복귀"), 10.0, []() { return !ActiveOptions() && Cast<UCombatMainMenuWidget>(ActiveMenu()); });
	Do([this, State]() { TestEqual(TEXT("closing saves the arrow-key change"), SavedSensitivity(), State->Chosen, 0.001f); });

	// 전투 맵에서 감도가 시점 회전에 곱해지는지 잰다(같은 마우스 이동, 감도 1 대 저장한 값).
	Do([]() { Menu()->HostGame(); });
	const FString HostMapName = GetDefault<UCombatSessionSettings>()->HostMap.ToSoftObjectPath().GetAssetName();
	WaitFor(TEXT("호스트한 전투 맵"), 120.0, [HostMapName]() { return OnMap(HostMapName) && Player() && Player()->GetPawn(); });
	Settle(1.0);
	Do([State, Yaw]()
	{
		UCombatUserSettings::Get().SetMouseSensitivity(1.f);
		State->StartYaw = Yaw();
		MoveMouseX(Player(), 20.f);
	});
	Settle(0.3);
	Do([State, Yaw]()
	{
		State->YawAtSensitivityOne = FMath::FindDeltaAngleDegrees(State->StartYaw, Yaw());
		UCombatUserSettings::Get().SetMouseSensitivity(State->Chosen);
		State->StartYaw = Yaw();
		MoveMouseX(Player(), 20.f);
	});
	Settle(0.3);
	Do([this, State, Yaw]()
	{
		const float Turned = FMath::FindDeltaAngleDegrees(State->StartYaw, Yaw());
		AddInfo(FString::Printf(TEXT("마우스 X 20카운트: 감도 1.00에서 %.3f도, 감도 %.2f에서 %.3f도"),
			State->YawAtSensitivityOne, State->Chosen, Turned));
		// 엔진 AxisConfig 0.07만 한 번 걸린다(시야각 90에서 1카운트 = 0.07도). 이중 배율이면 0.098도가 나온다.
		TestEqual(TEXT("sensitivity 1.00 turns 0.07 degrees per mouse count"), State->YawAtSensitivityOne, 20.f * 0.07f, 0.05f);
		const float Expected = State->YawAtSensitivityOne * State->Chosen;
		TestEqual(FString::Printf(TEXT("sensitivity %.2f turns %.2fx as far"), State->Chosen, State->Chosen),
			Turned, Expected, Expected * 0.02f + 0.002f);
	});

	// 게임 메뉴 → 설정. 같은 값이 보이고, Esc는 게임 메뉴로 돌아간다.
	Do([]() { CastChecked<ACombatPlayerController>(Player())->OpenGameMenu(); });
	WaitFor(TEXT("Esc 게임 메뉴"), 10.0, []() { return Cast<UCombatGameMenuWidget>(ActiveMenu()) != nullptr; });
	Do([]() { Menu()->OpenOptions(); });
	WaitFor(TEXT("게임 메뉴에서 연 설정 화면"), 10.0, []() { return ActiveOptions() != nullptr; });
	Settle(0.5);
	Do([this, State]()
	{
		UCombatOptionsWidget* Options = ActiveOptions();
		TestEqual(TEXT("slider shows the saved value"), Options->GetMouseSensitivitySlider()->GetValue(), State->Chosen, 0.001f);
		TestEqual(TEXT("value text matches"), ShownValue(Options), Menu()->GetMouseSensitivityText().ToString());
		TestTrue(TEXT("combat input stays blocked under the options screen"),
			CastChecked<ACombatPlayerController>(Player())->IsCombatInputBlockedByUI());
		TestTrue(TEXT("game menu stays active under the options screen"), Cast<UCombatGameMenuWidget>(ActiveMenu()) != nullptr);
	});
	Shot(TEXT("03_OptionsFromGameMenu"));
	Do([]() { PressKey(EKeys::Escape); });
	WaitFor(TEXT("Esc로 게임 메뉴 복귀"), 10.0, []() { return !ActiveOptions() && Cast<UCombatGameMenuWidget>(ActiveMenu()); });
	Shot(TEXT("04_BackToGameMenu"));

	// 실패해도 사용자의 감도는 원래대로 저장해 둔다.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([State]()
	{
		UCombatUserSettings::Get().SetMouseSensitivity(State->Original);
		UCombatUserSettings::Get().SaveSettings();
		return true;
	}));
	return true;
}

#endif
