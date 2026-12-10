#include "UI/CombatUIManagerSubsystem.h"
#include "CombatSessionSubsystem.h"
#include "CommonActivatableWidget.h"
#include "CommonInputSubsystem.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatMenuViewModel.h"

UCombatUIManagerSubsystem* UCombatUIManagerSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World =
		WorldContextObject && GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return UGameInstance::GetSubsystem<UCombatUIManagerSubsystem>(World ? World->GetGameInstance() : nullptr);
}

UObject* UCombatUIManagerSubsystem::FindViewModelForPlayer(
	const APlayerController* PlayerController, const UClass* ViewModelClass)
{
	if (!PlayerController || !ViewModelClass || !ViewModelClass->IsChildOf<UCombatMenuViewModel>())
	{
		return nullptr;
	}
	UCombatUIManagerSubsystem* UI = Get(PlayerController);
	return UI ? UI->GetMenuViewModel(PlayerController->GetLocalPlayer()) : nullptr;
}

bool UCombatUIManagerSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UGameInstance* GameInstance = Cast<UGameInstance>(Outer);
	return !GameInstance || !GameInstance->IsDedicatedServerInstance();
}

void UCombatUIManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &UCombatUIManagerSubsystem::HandleWorldCleanup);
}

void UCombatUIManagerSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	for (FCombatPlayerUI& Player : Players)
	{
		ReleaseLayout(Player);
	}
	Players.Reset();
	Super::Deinitialize();
}

FCombatPlayerUI& UCombatUIManagerSubsystem::FindOrAddPlayer(ULocalPlayer* LocalPlayer)
{
	Players.RemoveAll([](const FCombatPlayerUI& Player) { return !Player.LocalPlayer.IsValid(); });
	for (FCombatPlayerUI& Player : Players)
	{
		if (Player.LocalPlayer == LocalPlayer)
		{
			return Player;
		}
	}
	FCombatPlayerUI& Player = Players.AddDefaulted_GetRef();
	Player.LocalPlayer = LocalPlayer;
	return Player;
}

UCombatMenuViewModel* UCombatUIManagerSubsystem::GetMenuViewModel(ULocalPlayer* LocalPlayer)
{
	if (!LocalPlayer)
	{
		return nullptr;
	}
	FCombatPlayerUI& Player = FindOrAddPlayer(LocalPlayer);
	if (!Player.MenuViewModel)
	{
		Player.MenuViewModel = NewObject<UCombatMenuViewModel>(this);
		Player.MenuViewModel->Initialize(LocalPlayer, GetGameInstance()->GetSubsystem<UCombatSessionSubsystem>());
	}
	return Player.MenuViewModel;
}

UCombatRootLayout* UCombatUIManagerSubsystem::GetRootLayout(const APlayerController* PlayerController)
{
	ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;
	if (!LocalPlayer || !World || World->bIsTearingDown || !FApp::CanEverRender())
	{
		return nullptr;
	}
	FCombatPlayerUI& Player = FindOrAddPlayer(LocalPlayer);
	if (Player.RootLayout && Player.Owner == PlayerController && Player.World == World)
	{
		return Player.RootLayout;
	}
	ReleaseLayout(Player);
	const TSubclassOf<UCombatRootLayout> LayoutClass = GetDefault<UCombatUISettings>()->RootLayoutClass.LoadSynchronous();
	if (!LayoutClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatUI] Project Settings > Combat UI > RootLayoutClass가 비어 있어 UI를 표시하지 않습니다."));
		return nullptr;
	}
	UCombatRootLayout* Layout = CreateWidget<UCombatRootLayout>(const_cast<APlayerController*>(PlayerController), LayoutClass);
	if (!Layout)
	{
		return nullptr;
	}
	// 레이어 위젯들보다 위에 그려지도록 높은 ZOrder로 플레이어 화면에 붙인다.
	Layout->AddToPlayerScreen(1000);
	Player.RootLayout = Layout;
	Player.Owner = PlayerController;
	Player.World = World;
	if (Player.MenuViewModel)
	{
		Player.MenuViewModel->HandleWorldChanged();
	}
	return Layout;
}

void UCombatUIManagerSubsystem::ReleaseLayout(FCombatPlayerUI& Player)
{
	if (Player.RootLayout)
	{
		Player.RootLayout->RemoveFromParent();
	}
	Player.RootLayout = nullptr;
	Player.Owner.Reset();
	Player.World.Reset();
}

void UCombatUIManagerSubsystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	for (FCombatPlayerUI& Player : Players)
	{
		if (Player.RootLayout && (!Player.World.IsValid() || Player.World.Get() == World))
		{
			ReleaseLayout(Player);
		}
	}
}

UCommonActivatableWidget* UCombatUIManagerSubsystem::PushContentToLayer(
	const APlayerController* PlayerController, ECombatUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass)
{
	UCombatRootLayout* Layout = WidgetClass ? GetRootLayout(PlayerController) : nullptr;
	return Layout ? Layout->PushToLayer(Layer, WidgetClass) : nullptr;
}

void UCombatUIManagerSubsystem::PushStreamedContentToLayer(const APlayerController* PlayerController, ECombatUILayer Layer,
	TSoftClassPtr<UCommonActivatableWidget> WidgetClass, TFunction<void(UCommonActivatableWidget*)> OnPushed)
{
	auto Finish = [&OnPushed](UCommonActivatableWidget* Widget)
	{
		if (OnPushed)
		{
			OnPushed(Widget);
		}
	};
	if (WidgetClass.IsNull() || !GetRootLayout(PlayerController))
	{
		Finish(nullptr);
		return;
	}
	if (UClass* Loaded = WidgetClass.Get())
	{
		Finish(PushContentToLayer(PlayerController, Layer, Loaded));
		return;
	}
	if (!UAssetManager::IsInitialized())
	{
		Finish(PushContentToLayer(PlayerController, Layer, WidgetClass.LoadSynchronous()));
		return;
	}
	ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
	const FName Token = SuspendInput(LocalPlayer);
	TWeakObjectPtr<const APlayerController> WeakController(PlayerController);
	TWeakObjectPtr<ULocalPlayer> WeakLocalPlayer(LocalPlayer);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(WidgetClass.ToSoftObjectPath(),
		FStreamableDelegate::CreateWeakLambda(this,
			[this, WeakController, WeakLocalPlayer, Token, Layer, WidgetClass, OnPushed = MoveTemp(OnPushed)]()
			{
				ResumeInput(WeakLocalPlayer.Get(), Token);
				UCommonActivatableWidget* Widget = nullptr;
				if (const APlayerController* Controller = WeakController.Get())
				{
					Widget = PushContentToLayer(Controller, Layer, WidgetClass.Get());
				}
				if (OnPushed)
				{
					OnPushed(Widget);
				}
			}));
}

void UCombatUIManagerSubsystem::ShowConfirmation(const APlayerController* PlayerController, const FText& Title,
	const FText& Body, const FText& ConfirmLabel, FCombatDialogResult OnResult)
{
	const TSoftClassPtr<UCombatConfirmationDialog>& DialogClass = GetDefault<UCombatUISettings>()->ConfirmationDialogClass;
	if (DialogClass.IsNull() || !GetRootLayout(PlayerController))
	{
		OnResult.ExecuteIfBound(false);
		return;
	}
	PushStreamedContentToLayer(PlayerController, ECombatUILayer::Modal,
		TSoftClassPtr<UCommonActivatableWidget>(DialogClass.ToSoftObjectPath()),
		[Title, Body, ConfirmLabel, OnResult](UCommonActivatableWidget* Widget) mutable
		{
			if (UCombatConfirmationDialog* Dialog = Cast<UCombatConfirmationDialog>(Widget))
			{
				Dialog->SetupDialog(Title, Body, ConfirmLabel, MoveTemp(OnResult));
			}
			else
			{
				OnResult.ExecuteIfBound(false);
			}
		});
}

FName UCombatUIManagerSubsystem::SuspendInput(ULocalPlayer* LocalPlayer)
{
	UCommonInputSubsystem* Input = LocalPlayer ? UCommonInputSubsystem::Get(LocalPlayer) : nullptr;
	if (!Input)
	{
		return NAME_None;
	}
	FName Token(TEXT("CombatUIStreaming"));
	Token.SetNumber(++InputSuspensions);
	for (const ECommonInputType Type : {ECommonInputType::MouseAndKeyboard, ECommonInputType::Gamepad, ECommonInputType::Touch})
	{
		Input->SetInputTypeFilter(Type, Token, true);
	}
	return Token;
}

void UCombatUIManagerSubsystem::ResumeInput(ULocalPlayer* LocalPlayer, FName Token)
{
	UCommonInputSubsystem* Input = LocalPlayer && !Token.IsNone() ? UCommonInputSubsystem::Get(LocalPlayer) : nullptr;
	if (!Input)
	{
		return;
	}
	for (const ECommonInputType Type : {ECommonInputType::MouseAndKeyboard, ECommonInputType::Gamepad, ECommonInputType::Touch})
	{
		Input->SetInputTypeFilter(Type, Token, false);
	}
}
