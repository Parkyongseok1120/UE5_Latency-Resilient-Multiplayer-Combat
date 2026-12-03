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
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "UObject/Package.h"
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

	double AngleDegrees(const FQuat& Rotation)
	{
		const double Degrees = FMath::RadiansToDegrees(Rotation.GetAngle());
		return Degrees > 180.0 ? 360.0 - Degrees : Degrees;
	}

	struct FRagdollJointSample
	{
		FName Joint;
		double PoseSwing = 0.0; // 사망 직전 자세의 관절 각도. 관절 기준 프레임에서 잰 값.
		double PoseTwist = 0.0;
		double SwingLimit = 0.0;
		double TwistLimit = 0.0;
		double Snap = 0.0; // 래그돌 첫 두 물리 프레임 동안 관절이 돈 각도
		double AnchorError = 0.0; // 사망 직전 자세에서 관절 위치가 피직스 에셋의 관절 위치와 어긋난 거리(cm)
		FString Between; // 부모 바디 본과 자식 바디 본 사이의, 바디 없는 본
	};

	// 라이플 자세로 선 Aemeath를 죽이고, 래그돌 첫 두 프레임 동안 각 관절이 얼마나 튀는지 잰다.
	TArray<FRagdollJointSample> MeasureRagdollStart(UCharacterDataAsset* Data, TFunctionRef<void(UPhysicsAsset*)> Edit,
		double& OutPelvisDrop, TArray<FString>& OutTrace)
	{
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
		UPhysicsAsset* Asset = DuplicateObject(Mesh->GetPhysicsAsset(), GetTransientPackage());
		Edit(Asset);
		Asset->UpdateBodySetupIndexMap();
		Asset->UpdateBoundsBodiesArray();
		Mesh->SetPhysicsAsset(Asset, true);
		PC->SetControlRotation(FRotator::ZeroRotator);
		Fixture.Advance(0.4f);

		TArray<FRagdollJointSample> Samples;
		TArray<FQuat> Before;
		for (const UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
		{
			const FConstraintInstance& Joint = Template->DefaultInstance;
			const FQuat Child = Mesh->GetBoneQuaternion(Joint.ConstraintBone1);
			const FQuat Parent = Mesh->GetBoneQuaternion(Joint.ConstraintBone2);
			const FQuat Relative = (Parent * Joint.GetRefFrame(EConstraintFrame::Frame2).GetRotation()).Inverse() *
				(Child * Joint.GetRefFrame(EConstraintFrame::Frame1).GetRotation());
			FQuat Swing, Twist;
			Relative.ToSwingTwist(FVector::ForwardVector, Swing, Twist);
			FRagdollJointSample& Sample = Samples.AddDefaulted_GetRef();
			Sample.Joint = Joint.ConstraintBone1;
			Sample.PoseSwing = AngleDegrees(Swing);
			Sample.PoseTwist = AngleDegrees(Twist);
			Sample.SwingLimit = FMath::Max(Joint.GetAngularSwing1Limit(), Joint.GetAngularSwing2Limit());
			Sample.TwistLimit = Joint.GetAngularTwistLimit();
			const FTransform ChildTM = Mesh->GetBoneTransform(Mesh->GetBoneIndex(Joint.ConstraintBone1));
			const FTransform ParentTM = Mesh->GetBoneTransform(Mesh->GetBoneIndex(Joint.ConstraintBone2));
			Sample.AnchorError =
				FVector::Distance(ParentTM.TransformPosition(Joint.GetRefFrame(EConstraintFrame::Frame2).GetLocation()),
					ChildTM.TransformPosition(Joint.GetRefFrame(EConstraintFrame::Frame1).GetLocation()));
			for (FName Bone = Mesh->GetParentBone(Joint.ConstraintBone1); !Bone.IsNone() && Bone != Joint.ConstraintBone2;
				 Bone = Mesh->GetParentBone(Bone))
			{
				Sample.Between += Bone.ToString() + TEXT(" ");
			}
			Before.Add(Parent.Inverse() * Child);
		}
		const double PelvisBefore = Mesh->GetBoneLocation(TEXT("Bip001Pelvis")).Z;

		const auto Trace = [&](const TCHAR* When)
		{
			// 바디가 본과 얼마나 다른지, 바디끼리 잰 관절 각도가 사망 전 자세에서 얼마나 바뀌었는지.
			const UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Mesh->GetAnimInstance());
			FString Line = FString::Printf(TEXT("%s: paused %d anim %s ikalpha %.2f aimpitch %.1f speed %.1f montage %d |"), When,
				Mesh->bPauseAnims, Anim ? *Anim->GetClass()->GetName() : TEXT("none"), Anim ? Anim->LeftHandIKAlpha : -1.f,
				Anim ? Anim->AimPitch : 0.f, Anim ? Anim->LocomotionSpeed : 0.f, Anim && Anim->IsAnyMontagePlaying());
			for (int32 Index = 0; Index < Samples.Num(); ++Index)
			{
				const FConstraintInstance& Joint = Asset->ConstraintSetup[Index]->DefaultInstance;
				const FBodyInstance* ChildBody = Mesh->GetBodyInstance(Joint.ConstraintBone1);
				const FBodyInstance* ParentBody = Mesh->GetBodyInstance(Joint.ConstraintBone2);
				if (!ChildBody || !ParentBody)
				{
					Line += FString::Printf(TEXT(" %s(no body)"), *Joint.ConstraintBone1.ToString());
					continue;
				}
				const FQuat ChildQ = ChildBody->GetUnrealWorldTransform().GetRotation();
				const FQuat BodyJoint = ParentBody->GetUnrealWorldTransform().GetRotation().Inverse() * ChildQ;
				Line += FString::Printf(TEXT(" %s spin %.0f deg/s body-bone %.0f joint %.0f sim %d;"),
					*Joint.ConstraintBone1.ToString().Replace(TEXT("Bip001"), TEXT("")),
					FMath::RadiansToDegrees(ChildBody->GetUnrealWorldAngularVelocityInRadians().Size()),
					FMath::RadiansToDegrees(ChildQ.AngularDistance(Mesh->GetBoneQuaternion(Joint.ConstraintBone1))),
					FMath::RadiansToDegrees(Before[Index].AngularDistance(BodyJoint)),
					Mesh->IsSimulatingPhysics(Joint.ConstraintBone1));
			}
			OutTrace.Add(Line);
		};
		// 살아 있는 동안의 프레임 간 관절 변화. 정지 자세라면 거의 0이어야 한다.
		for (int32 Frame = 0; Frame < 4; ++Frame)
		{
			TArray<FQuat> Previous;
			for (const UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
			{
				const FConstraintInstance& Joint = Template->DefaultInstance;
				Previous.Add(Mesh->GetBoneQuaternion(Joint.ConstraintBone2).Inverse() *
					Mesh->GetBoneQuaternion(Joint.ConstraintBone1));
			}
			++GFrameCounter;
			Fixture.World->Tick(LEVELTICK_All, Frame < 2 ? 0.05f : 1.f / 60.f);
			FString Line = FString::Printf(TEXT("alive frame %d dt %.3f (bodies %d):"), Frame, Frame < 2 ? 0.05f : 1.f / 60.f, Mesh->Bodies.Num());
			for (const TCHAR* Bone : {TEXT("Bip001LUpperArm"), TEXT("Bip001LForearm"), TEXT("Bip001LHand"), TEXT("Bip001RForearm")})
			{
				if (const FBodyInstance* Body = Mesh->GetBodyInstance(Bone))
				{
					Line += FString::Printf(TEXT(" [%s body-bone %.0f spin %.0f]"), Bone + 6,
						FMath::RadiansToDegrees(Body->GetUnrealWorldTransform().GetRotation().AngularDistance(Mesh->GetBoneQuaternion(Bone))),
						FMath::RadiansToDegrees(Body->GetUnrealWorldAngularVelocityInRadians().Size()));
				}
			}
			for (int32 Index = 0; Index < Previous.Num(); ++Index)
			{
				const FConstraintInstance& Joint = Asset->ConstraintSetup[Index]->DefaultInstance;
				const double Change = FMath::RadiansToDegrees(Previous[Index].AngularDistance(
					Mesh->GetBoneQuaternion(Joint.ConstraintBone2).Inverse() * Mesh->GetBoneQuaternion(Joint.ConstraintBone1)));
				if (Change > 1.0)
				{
					Line += FString::Printf(TEXT(" %s %.1f;"), *Joint.ConstraintBone1.ToString().Replace(TEXT("Bip001"), TEXT("")), Change);
				}
			}
			OutTrace.Add(Line);
		}
		for (int32 Index = 0; Index < Before.Num(); ++Index)
		{
			const FConstraintInstance& Joint = Asset->ConstraintSetup[Index]->DefaultInstance;
			Before[Index] = Mesh->GetBoneQuaternion(Joint.ConstraintBone2).Inverse() * Mesh->GetBoneQuaternion(Joint.ConstraintBone1);
		}
		for (const TCHAR* Bone : {TEXT("Bip001LFoot"), TEXT("Bip001RFoot"), TEXT("Bip001LCalf")})
		{
			if (const FBodyInstance* Body = Mesh->GetBodyInstance(Bone))
			{
				OutTrace.Add(FString::Printf(TEXT("%s body bottom %.1f cm above the floor, bone %.1f cm"), Bone,
					Body->GetBodyBounds().Min.Z, Mesh->GetBoneLocation(Bone).Z));
			}
		}
		const bool bUsesEdited = Mesh->GetPhysicsAsset() == Asset;
		Pawn->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
		OutTrace.Add(FString::Printf(TEXT("edited asset in use %d->%d, bodies %d, constraints %d, first joint linear %d swing %d"),
			bUsesEdited, Mesh->GetPhysicsAsset() == Asset, Mesh->Bodies.Num(), Mesh->Constraints.Num(),
			Mesh->Constraints.Num() ? int32(Mesh->Constraints[0]->GetLinearXMotion()) : -1,
			Mesh->Constraints.Num() ? int32(Mesh->Constraints[0]->GetAngularSwing1Motion()) : -1));
		Trace(TEXT("death"));
		for (int32 Frame = 0; Frame < 2; ++Frame)
		{
			++GFrameCounter;
			Fixture.World->Tick(LEVELTICK_All, 1.f / 60.f);
			Trace(Frame == 0 ? TEXT("frame1") : TEXT("frame2"));
		}
		for (int32 Index = 0; Index < Samples.Num(); ++Index)
		{
			const FConstraintInstance& Joint = Asset->ConstraintSetup[Index]->DefaultInstance;
			const FQuat After =
				Mesh->GetBoneQuaternion(Joint.ConstraintBone2).Inverse() * Mesh->GetBoneQuaternion(Joint.ConstraintBone1);
			Samples[Index].Snap = FMath::RadiansToDegrees(Before[Index].AngularDistance(After));
		}
		Fixture.Advance(0.5f);
		OutPelvisDrop = PelvisBefore - Mesh->GetBoneLocation(TEXT("Bip001Pelvis")).Z;
		return Samples;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatAemeathRagdollStartTest, "LatencyCombat.Animation.AemeathRagdollStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatAemeathRagdollStartTest::RunTest(const FString& Parameters)
{
	using namespace CombatGeneratedContentTests;
	UCharacterDataAsset* Data =
		LoadObject<UCharacterDataAsset>(nullptr, TEXT("/Game/Data/DA_Character_Aemeath.DA_Character_Aemeath"));
	if (!TestNotNull(TEXT("Aemeath character data exists"), Data))
	{
		return false;
	}
	const auto MaxSnap = [](const TArray<FRagdollJointSample>& Samples)
	{
		double Max = 0.0;
		for (const FRagdollJointSample& Sample : Samples)
		{
			Max = FMath::Max(Max, Sample.Snap);
		}
		return Max;
	};
	double Drop = 0.0;
	TArray<FString> Trace;
	const TArray<FRagdollJointSample> Current = MeasureRagdollStart(Data, [](UPhysicsAsset*) {}, Drop, Trace);
	for (const FString& Line : Trace)
	{
		AddInfo(Line);
	}
	for (const FRagdollJointSample& Sample : Current)
	{
		AddInfo(FString::Printf(TEXT("%s pose swing %.0f/%.0f twist %.0f/%.0f, anchor off %.1f cm, snap %.1f deg, via [%s]"),
			*Sample.Joint.ToString(), Sample.PoseSwing, Sample.SwingLimit, Sample.PoseTwist, Sample.TwistLimit,
			Sample.AnchorError, Sample.Snap, *Sample.Between));
	}
	AddInfo(FString::Printf(TEXT("Current: max snap %.1f deg, pelvis dropped %.1f cm in 0.5 s"), MaxSnap(Current), Drop));

	const TArray<FRagdollJointSample> AnimationOnly = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (USkeletalBodySetup* Body : Asset->SkeletalBodySetups)
			{
				Body->PhysicsType = PhysType_Kinematic;
			}
		},
		Drop, Trace);
	AddInfo(Trace.Last(3));
	AddInfo(FString::Printf(TEXT("Bodies kept kinematic (animation only): max snap %.1f deg"), MaxSnap(AnimationOnly)));
	for (const FRagdollJointSample& Sample : AnimationOnly)
	{
		AddInfo(FString::Printf(TEXT("  animation-only %s snap %.1f deg"), *Sample.Joint.ToString(), Sample.Snap));
	}

	const TArray<FRagdollJointSample> FreeLinear = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
			{
				Template->DefaultInstance.SetLinearXMotion(LCM_Free);
				Template->DefaultInstance.SetLinearYMotion(LCM_Free);
				Template->DefaultInstance.SetLinearZMotion(LCM_Free);
				Template->SetDefaultProfile(Template->DefaultInstance);
			}
		},
		Drop, Trace);
	AddInfo(Trace.Last(3));
	AddInfo(FString::Printf(TEXT("Joints free to separate: max snap %.1f deg"), MaxSnap(FreeLinear)));

	const TArray<FRagdollJointSample> FreeAngular = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
			{
				Template->DefaultInstance.SetAngularSwing1Motion(ACM_Free);
				Template->DefaultInstance.SetAngularSwing2Motion(ACM_Free);
				Template->DefaultInstance.SetAngularTwistMotion(ACM_Free);
				Template->SetDefaultProfile(Template->DefaultInstance);
			}
		},
		Drop, Trace);
	AddInfo(Trace.Last(3));
	AddInfo(FString::Printf(TEXT("No joint angle limits: max snap %.1f deg"), MaxSnap(FreeAngular)));
	for (const FRagdollJointSample& Sample : FreeAngular)
	{
		AddInfo(FString::Printf(TEXT("  free-angle %s snap %.1f deg"), *Sample.Joint.ToString(), Sample.Snap));
	}
	const TArray<FRagdollJointSample> FreeAngularNoCollision = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
			{
				Template->DefaultInstance.SetAngularSwing1Motion(ACM_Free);
				Template->DefaultInstance.SetAngularSwing2Motion(ACM_Free);
				Template->DefaultInstance.SetAngularTwistMotion(ACM_Free);
				Template->SetDefaultProfile(Template->DefaultInstance);
			}
			for (int32 A = 0; A < Asset->SkeletalBodySetups.Num(); ++A)
			{
				for (int32 B = A + 1; B < Asset->SkeletalBodySetups.Num(); ++B)
				{
					Asset->DisableCollision(A, B);
				}
			}
		},
		Drop, Trace);
	AddInfo(FString::Printf(TEXT("No angle limits, no body-body collision: max snap %.1f deg"), MaxSnap(FreeAngularNoCollision)));

	const TArray<FRagdollJointSample> NoSelfCollision = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (int32 A = 0; A < Asset->SkeletalBodySetups.Num(); ++A)
			{
				for (int32 B = A + 1; B < Asset->SkeletalBodySetups.Num(); ++B)
				{
					Asset->DisableCollision(A, B);
				}
			}
		},
		Drop, Trace);
	AddInfo(FString::Printf(TEXT("No body-body collision: max snap %.1f deg"), MaxSnap(NoSelfCollision)));

	const TArray<FRagdollJointSample> Loose = MeasureRagdollStart(Data,
		[](UPhysicsAsset* Asset)
		{
			for (UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
			{
				Template->DefaultInstance.SetLinearXMotion(LCM_Free);
				Template->DefaultInstance.SetLinearYMotion(LCM_Free);
				Template->DefaultInstance.SetLinearZMotion(LCM_Free);
				Template->DefaultInstance.SetAngularSwing1Motion(ACM_Free);
				Template->DefaultInstance.SetAngularSwing2Motion(ACM_Free);
				Template->DefaultInstance.SetAngularTwistMotion(ACM_Free);
				Template->SetDefaultProfile(Template->DefaultInstance);
			}
			for (int32 A = 0; A < Asset->SkeletalBodySetups.Num(); ++A)
			{
				for (int32 B = A + 1; B < Asset->SkeletalBodySetups.Num(); ++B)
				{
					Asset->DisableCollision(A, B);
				}
			}
		},
		Drop, Trace);
	AddInfo(Trace.Last(3));
	AddInfo(FString::Printf(TEXT("No joints or self-collision at all: max snap %.1f deg"), MaxSnap(Loose)));
	return true;
}
#endif
