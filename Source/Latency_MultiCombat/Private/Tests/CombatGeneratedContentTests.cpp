#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "CombatTestWorld.h"
#include "Animation/CombatAnimInstance.h"
#include "Character/TrueSyncCharacterShadingComponent.h"
#include "CommonButtonBase.h"
#include "CommonInputSettings.h"
#include "CommonTextBlock.h"
#include "ICommonInputModule.h"
#include "Components/CapsuleComponent.h"
#include "Components/ListView.h"
#include "Engine/DamageEvents.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "MVVMSubsystem.h"
#include "UI/CombatUIConversionLibrary.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "UI/Widgets/CombatRootLayout.h"
#include "View/MVVMView.h"

namespace CombatGeneratedContentTests
{
	// Fires the same dynamic delegate Slate fires on a click, so MVVM events bound in the WBP run.
	void Click(UCommonButtonBase* Button)
	{
		FMulticastDelegateProperty* Property = CastFieldChecked<FMulticastDelegateProperty>(
			UCommonButtonBase::StaticClass()->FindPropertyByName(TEXT("OnButtonBaseClicked")));
		struct
		{
			UCommonButtonBase* Button;
		} Params{Button};
		Property->GetMulticastDelegate(Property->ContainerPtrToValuePtr<void>(Button))
			->ProcessDelegate<UObject>(&Params);
	}

	FString TextOf(const UUserWidget* Widget, FName Name)
	{
		const UCommonTextBlock* Text = Cast<UCommonTextBlock>(Widget->GetWidgetFromName(Name));
		return Text ? Text->GetText().ToString() : TEXT("<missing>");
	}

	UObject* ViewModelOf(const UUserWidget* Widget, FName Name)
	{
		const UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(Widget);
		return View ? View->GetViewModel(Name).GetObject() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatGeneratedWidgetsTest, "LatencyCombat.UI.GeneratedWidgetsBindViewModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatGeneratedWidgetsTest::RunTest(const FString& Parameters)
{
	using namespace CombatGeneratedContentTests;
	const UCombatUISettings* Settings = GetDefault<UCombatUISettings>();
	const TSubclassOf<UCombatRootLayout> LayoutClass = Settings->RootLayoutClass.LoadSynchronous();
	const TSubclassOf<UCombatActivatableWidget> HUDClass = Settings->GameHUDClass.LoadSynchronous();
	const TSubclassOf<UCombatActivatableWidget> ControlsClass = Settings->ExperimentControlsClass.LoadSynchronous();
	if (!TestNotNull(TEXT("Root layout WBP is configured"), LayoutClass.Get()) ||
		!TestNotNull(TEXT("Game HUD WBP is configured"), HUDClass.Get()) ||
		!TestNotNull(TEXT("Experiment controls WBP is configured"), ControlsClass.Get()))
	{
		return false;
	}

	FFPSBaselineTestWorld Fixture;
	ACombatPlayerController* PC = Fixture.SpawnPlayer(FVector(0, 0, 300), ETeamSide::Red);
	PC->SetAsLocalPlayerController();
	// Widgets need an owning local player, and the resolver finds the HUD through it. The world is never
	// ticked here, so the player has no viewport or input to drive. Its CommonInput subsystem never
	// starts either, so load the input data that subsystem would have loaded.
	ICommonInputModule::GetSettings().LoadData();
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	LocalPlayer->PlayerController = PC;
	PC->Player = LocalPlayer;
	ON_SCOPE_EXIT
	{
		PC->Player = nullptr;
	};
	PC->ClientSetHUD(ACombatHUD::StaticClass());
	ACombatHUD* HUD = Cast<ACombatHUD>(PC->GetHUD());
	if (!TestNotNull(TEXT("HUD exists"), HUD))
	{
		return false;
	}
	HUD->RefreshViewModels();

	UCombatRootLayout* Root = CreateWidget<UCombatRootLayout>(PC, LayoutClass);
	if (!TestNotNull(TEXT("Root layout instantiates"), Root))
	{
		return false;
	}
	// The viewport would own this Slate widget in game. Dropping it would destruct every widget and its view.
	const TSharedRef<SWidget> RootSlate = Root->TakeWidget();
	UCommonActivatableWidget* GameHUD = Root->PushToLayer(ECombatUILayer::Game, HUDClass);
	if (!TestNotNull(TEXT("Game HUD is pushed to the game layer"), GameHUD))
	{
		return false;
	}
	const UMVVMView* HUDView = UMVVMSubsystem::GetViewFromUserWidget(GameHUD);
	TestTrue(TEXT("HUD view is constructed with its sources"), HUDView && HUDView->AreSourcesInitialized());
	TestTrue(TEXT("Resolver gives the HUD the player's viewmodel"),
		ViewModelOf(GameHUD, TEXT("Player")) == HUD->GetPlayerViewModel());
	TestTrue(TEXT("Resolver gives the HUD the match viewmodel"),
		ViewModelOf(GameHUD, TEXT("Match")) == HUD->GetMatchViewModel());

	ACombatPlayerState* PS = PC->GetPlayerState<ACombatPlayerState>();
	PS->Health->ApplyDamage(17.f);
	const FString ExpectedHealth = UCombatUIConversionLibrary::RoundToText(PS->Health->GetHealth()).ToString();
	AddInfo(FString::Printf(TEXT("Text_Health=%s expected=%s"), *TextOf(GameHUD, TEXT("Text_Health")), *ExpectedHealth));
	TestEqual(TEXT("Health text follows the viewmodel"), TextOf(GameHUD, TEXT("Text_Health")), ExpectedHealth);
	const UListView* Roster = Cast<UListView>(GameHUD->GetWidgetFromName(TEXT("List_Roster")));
	if (TestNotNull(TEXT("Roster list exists"), Roster))
	{
		TestEqual(TEXT("Roster list items come from the match viewmodel"), Roster->GetNumItems(),
			HUD->GetMatchViewModel()->GetRoster().Num());
	}

	PC->ToggleExperimentCursor();
	UCombatExperimentViewModel* ExperimentVM = HUD->GetExperimentViewModel();
	UCommonActivatableWidget* Controls = Root->PushToLayer(ECombatUILayer::Menu, ControlsClass);
	if (!TestNotNull(TEXT("Experiment controls are pushed to the menu layer"), Controls))
	{
		return false;
	}
	TestTrue(TEXT("Resolver gives the controls the experiment viewmodel"),
		ViewModelOf(Controls, TEXT("Experiment")) == ExperimentVM);
	UCommonButtonBase* RewindOff = Cast<UCommonButtonBase>(Controls->GetWidgetFromName(TEXT("Btn_RewindOff")));
	if (!TestNotNull(TEXT("Rewind off button exists"), RewindOff))
	{
		return false;
	}
	ACombatGameState* State = Fixture.World->GetGameState<ACombatGameState>();
	const bool bRewindBefore = State->LagCompensation.bEnabled;
	Click(RewindOff);
	TestTrue(TEXT("Rewind starts enabled"), bRewindBefore);
	TestFalse(TEXT("Clicking the button runs the viewmodel command"), State->LagCompensation.bEnabled);
	TestEqual(TEXT("Rewind text follows the command result"), TextOf(Controls, TEXT("Text_Rewind")),
		UCombatUIConversionLibrary::OnOffToText(false).ToString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatAemeathCharacterTest, "LatencyCombat.Animation.AemeathRifle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatAemeathCharacterTest::RunTest(const FString& Parameters)
{
	UCharacterDataAsset* Data =
		LoadObject<UCharacterDataAsset>(nullptr, TEXT("/Game/Data/DA_Character_Aemeath.DA_Character_Aemeath"));
	if (!TestNotNull(TEXT("Aemeath character data exists"), Data))
	{
		return false;
	}
	TestTrue(TEXT("Players spawn as Aemeath by default"), GetDefault<ACombatCharacter>()->CharacterData.Get() == Data);

	FFPSBaselineTestWorld Fixture;
	AActor* Floor = Fixture.World->SpawnActor<AActor>();
	UBoxComponent* FloorCollision = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(FloorCollision);
	FloorCollision->SetBoxExtent(FVector(10000.f, 10000.f, 50.f));
	FloorCollision->SetCollisionProfileName(TEXT("BlockAll"));
	FloorCollision->RegisterComponent();
	Floor->SetActorLocation(FVector(0.f, 0.f, -50.f));

	ACombatCharacter* Pawn = Fixture.World->SpawnActorDeferred<ACombatCharacter>(
		ACombatCharacter::StaticClass(), FTransform(FVector(0.f, 0.f, 100.f)));
	Pawn->CharacterData = Data;
	UGameplayStatics::FinishSpawningActor(Pawn, Pawn->GetActorTransform());
	ACombatPlayerController* PC = Fixture.World->SpawnActor<ACombatPlayerController>();
	PC->SetAsLocalPlayerController();
	PC->GetPlayerState<ACombatPlayerState>()->SetTeam(ETeamSide::Red);
	PC->Possess(Pawn);
	USkeletalMeshComponent* Mesh = Pawn->GetMesh();
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Fixture.Advance(0.4f);

	TestTrue(TEXT("Body uses the Aemeath mesh"), Mesh->GetSkeletalMeshAsset() == Data->CharacterSkelMesh.Get());
	UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("Aemeath AnimBP uses the native aim/IK parent"), Anim))
	{
		return false;
	}
	TestTrue(TEXT("Aemeath AnimBP is the configured class"), Anim->GetClass() == Data->CharacterAnimClass.Get());
	ACombatWeapon* Weapon = Pawn->GetWeapon();
	if (!TestNotNull(TEXT("Aemeath spawns with the default rifle"), Weapon))
	{
		return false;
	}
	TestTrue(TEXT("Rifle attaches to the Aemeath grip socket"),
		Weapon->ThirdPersonMesh->GetAttachParent() == Mesh &&
			Weapon->ThirdPersonMesh->GetAttachSocketName() == TEXT("HandGrip_R"));
	TestTrue(TEXT("Toon look comes from the character data"), Pawn->Shading->GetLookAsset() == Data->LookAsset.Get());
	TestTrue(TEXT("Toon look writes the character stencil"), Mesh->bRenderCustomDepth);
	TestFalse(TEXT("Team tint leaves the toon materials untouched"),
		Mesh->GetMaterial(0) && Mesh->GetMaterial(0)->IsA<UMaterialInstanceDynamic>());

	const auto SupportHandError = [&]()
	{
		Mesh->GetBoneSpaceTransforms();
		const FTransform Grip = Weapon->WeaponData->LeftHandGripOffset *
			Weapon->ThirdPersonMesh->GetSocketTransform(Weapon->WeaponData->LeftHandGripSocketName);
		return FVector::Distance(Mesh->GetSocketLocation(TEXT("Bip001LHand")), Grip.GetLocation());
	};
	const auto BarrelError = [&](const FRotator& View)
	{
		Mesh->GetBoneSpaceTransforms();
		const FVector Barrel =
			Weapon->ThirdPersonMesh->GetSocketTransform(TEXT("Muzzle")).GetRotation().GetForwardVector();
		return FMath::RadiansToDegrees(
			FMath::Acos(FMath::Clamp(FVector::DotProduct(Barrel, View.Vector()), -1.0, 1.0)));
	};
	{
		// With aim and support-hand IK off, the rifle must sit where the source animation held its own weapon
		// (WeaponProp02 to WeaponProp01). This checks the generated HandGrip_R socket and the locomotion data.
		Anim->bEnableAimIK = false;
		Anim->bEnableLeftHandIK = false;
		PC->SetControlRotation(FRotator::ZeroRotator);
		Fixture.Advance(0.4f);
		Mesh->GetBoneSpaceTransforms();
		const FVector Props =
			(Mesh->GetSocketLocation(TEXT("WeaponProp01")) - Mesh->GetSocketLocation(TEXT("WeaponProp02"))).GetSafeNormal();
		const FVector Muzzle = Weapon->ThirdPersonMesh->GetSocketRotation(TEXT("Muzzle")).Vector();
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Props, Muzzle), -1.0, 1.0)));
		AddInfo(FString::Printf(TEXT("Aemeath authored pose: rifle vs source weapon %.1f deg, rifle origin to WeaponProp02 %.1f cm"),
			Angle, FVector::Distance(Weapon->ThirdPersonMesh->GetComponentLocation(), Mesh->GetSocketLocation(TEXT("WeaponProp02")))));
		TestTrue(TEXT("Rifle follows the source animation's weapon"), Angle < 3.0);
		Anim->bEnableAimIK = true;
		Anim->bEnableLeftHandIK = true;
	}
	for (const float Pitch : {30.f, -30.f, 0.f})
	{
		const FRotator View(Pitch, 0.f, 0.f);
		PC->SetControlRotation(View);
		Fixture.Advance(0.4f);
		AddInfo(FString::Printf(TEXT("Aemeath pitch=%.0f AimPitch=%.2f barrel error=%.2f support hand=%.2f cm"), Pitch,
			Anim->AimPitch, BarrelError(View), SupportHandError()));
		TestTrue(TEXT("Aim pitch follows the camera"), FMath::IsNearlyEqual(Anim->AimPitch, Pitch, 1.f));
		TestTrue(TEXT("Rifle barrel points along the view"), BarrelError(View) < 5.f);
		TestTrue(TEXT("Support hand reaches the rifle"), SupportHandError() < 2.f);
	}

	UCharacterMovementComponent* Movement = Pawn->GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Walking);
	for (float Elapsed = 0.f; Elapsed < 0.8f; Elapsed += 0.05f)
	{
		Pawn->AddMovementInput(FVector::ForwardVector);
		Fixture.Advance(0.05f);
	}
	AddInfo(FString::Printf(TEXT("Aemeath walking speed=%.1f direction=%.1f playrate=%.2f"), Anim->LocomotionSpeed,
		Anim->MoveDirection, Anim->LocomotionPlayRate));
	TestTrue(TEXT("Locomotion reads the ground speed"), Anim->LocomotionSpeed > 100.f);
	TestTrue(TEXT("Forward input maps to the forward samples"), FMath::Abs(Anim->MoveDirection) < 10.f);
	TestTrue(TEXT("Speeds past the run samples speed up the cycle"),
		Anim->LocomotionSpeed <= Anim->LocomotionReferenceSpeed || Anim->LocomotionPlayRate > 1.f);

	Weapon->Fire->FireWeapon();
	Fixture.Advance(0.05f);
	TestFalse(TEXT("Mannequin fire montage is not played on the Aemeath skeleton"), Anim->IsAnyMontagePlaying());

	// The capsule is the hitbox and the camera height is shared, so the body is scaled to the capsule
	// while the held rifle keeps its own size.
	AddInfo(FString::Printf(TEXT("Aemeath scale=%.3f head bone %.1f cm above the capsule bottom, camera %.1f cm"),
		Data->MeshScale,
		Mesh->GetBoneLocation(TEXT("Bip001Head")).Z - Pawn->GetCapsuleComponent()->Bounds.GetBox().Min.Z,
		Pawn->FirstPersonCamera->GetComponentLocation().Z - Pawn->GetCapsuleComponent()->Bounds.GetBox().Min.Z));
	TestTrue(TEXT("Aemeath is scaled up to the capsule height"), Data->MeshScale > 1.05f);
	TestTrue(TEXT("Body uses the character data scale"),
		FMath::IsNearlyEqual(Mesh->GetRelativeScale3D().X, Data->MeshScale, 0.001));
	TestTrue(TEXT("Held rifle keeps its own size"),
		Weapon->ThirdPersonMesh->GetComponentScale().Equals(FVector::OneVector, 0.01));

	TestNotNull(TEXT("Aemeath has a physics asset for the death ragdoll"), Mesh->GetPhysicsAsset());
	Pawn->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	TestTrue(TEXT("Death starts the ragdoll"), Pawn->Presentation->IsRagdollActive());
	TestTrue(TEXT("Ragdoll simulates the pelvis"), Mesh->IsSimulatingPhysics(TEXT("Bip001Pelvis")));
	return true;
}
#endif
