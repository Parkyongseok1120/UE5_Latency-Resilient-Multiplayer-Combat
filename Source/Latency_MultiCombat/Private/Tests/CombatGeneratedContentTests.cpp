#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "CombatTestWorld.h"
#include "Animation/CombatAnimInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/TrueSyncCharacterShadingComponent.h"
#include "CommonButtonBase.h"
#include "CommonInputSettings.h"
#include "CommonTextBlock.h"
#include "ICommonInputModule.h"
#include "Components/CapsuleComponent.h"
#include "Components/ListView.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "MVVMSubsystem.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "UI/CombatUIConversionLibrary.h"
#include "UI/CombatUISettings.h"
#include "UI/ViewModels/CombatExperimentViewModel.h"
#include "UI/ViewModels/CombatMatchViewModel.h"
#include "UI/ViewModels/CombatPlayerViewModel.h"
#include "UI/Widgets/CombatActivatableWidget.h"
#include "UI/Widgets/CombatRootLayout.h"
#include "UnrealClient.h"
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

	struct FRagdollJointSample
	{
		FName Joint;
		// 사망 직전 자세의 관절 각도(도). 관절 프레임에서 Swing1은 Z축, Swing2는 Y축, Twist는 X축 회전이다.
		double PoseSwing1 = 0.0;
		double PoseSwing2 = 0.0;
		double PoseTwist = 0.0;
		float Swing1Limit = 0.f;
		float Swing2Limit = 0.f;
		float TwistLimit = 0.f;
		double Snap = 0.0; // 래그돌 첫 두 물리 프레임(1/30초) 동안 관절이 돈 각도(도)

		bool IsInsideLimits(double Tolerance) const
		{
			const double Cone = FMath::Square(PoseSwing1 / FMath::Max(Swing1Limit + Tolerance, 1.0)) +
				FMath::Square(PoseSwing2 / FMath::Max(Swing2Limit + Tolerance, 1.0));
			return Cone <= 1.0 && FMath::Abs(PoseTwist) <= TwistLimit + Tolerance;
		}
	};

	struct FRagdollStart
	{
		TArray<FRagdollJointSample> Joints;
		double LowestFootBody = 0.0; // 사망 직전 발 바디 아랫면의 높이(cm). 바닥면이 0이다.
		double PelvisDrop = 0.0;     // 사망 0.5초 뒤 골반이 내려간 거리(cm)
		// 사망 2.5초 뒤 높이(cm). 3초에 리스폰되며 시체가 사라진다. 누웠으면 머리가 바닥 가까이 있다.
		double RestPelvisHeight = 0.0;
		double RestHeadHeight = 0.0;

		double MaxSnap() const
		{
			double Max = 0.0;
			for (const FRagdollJointSample& Joint : Joints)
			{
				Max = FMath::Max(Max, Joint.Snap);
			}
			return Max;
		}
	};

	// Pitch로 조준한 채 서 있거나(bRunning이면 앞으로 달리는) Aemeath를 죽이고, 래그돌 첫 두 프레임 동안 각 관절이
	// 얼마나 튀는지 잰다. 사망 자세가 관절 한계 밖이거나 바디가 바닥에 박혀 있으면, 솔버가 첫 프레임에 관절을
	// 한계 안으로 잡아당긴다. 달리는 자세는 보폭 늘리기로 다리가 저작된 클립보다 더 벌어진다.
	FRagdollStart MeasureRagdollStart(UCharacterDataAsset* Data, float Pitch, bool bRunning)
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
		PC->SetControlRotation(FRotator(Pitch, 0.f, 0.f));
		Fixture.Advance(0.6f);
		const auto Step = [&Fixture]()
		{
			++GFrameCounter;
			Fixture.World->Tick(LEVELTICK_All, 1.f / 60.f);
		};
		// 게임처럼 60 FPS 프레임 몇 개를 지나 사망시킨다. 바디 속도도 이 프레임 간격으로 정해진다.
		// 달리면 1초를 달려 최고 속도와 보폭이 자리 잡은 뒤에 죽인다.
		for (int32 Frame = 0; Frame < (bRunning ? 60 : 3); ++Frame)
		{
			if (bRunning)
			{
				Pawn->AddMovementInput(FVector::ForwardVector);
			}
			Step();
		}

		FRagdollStart Result;
		const UPhysicsAsset* Asset = Mesh->GetPhysicsAsset();
		TArray<FQuat> Before;
		for (const UPhysicsConstraintTemplate* Template : Asset->ConstraintSetup)
		{
			const FConstraintInstance& Joint = Template->DefaultInstance;
			const FQuat Child = Mesh->GetBoneQuaternion(Joint.ConstraintBone1);
			const FQuat Parent = Mesh->GetBoneQuaternion(Joint.ConstraintBone2);
			const FQuat Relative = (Parent * Joint.GetRefFrame(EConstraintFrame::Frame2).GetRotation()).Inverse() *
				(Child * Joint.GetRefFrame(EConstraintFrame::Frame1).GetRotation());
			FQuat Swing, Twist;
			Relative.GetNormalized().ToSwingTwist(FVector::XAxisVector, Swing, Twist);
			if (Swing.W < 0.0)
			{
				Swing = Swing * -1.0;
			}
			FVector Axis;
			double Angle;
			Swing.ToAxisAndAngle(Axis, Angle);
			FRagdollJointSample& Sample = Result.Joints.AddDefaulted_GetRef();
			Sample.Joint = Joint.ConstraintBone1;
			Sample.PoseSwing1 = FMath::RadiansToDegrees(Axis.Z * Angle);
			Sample.PoseSwing2 = FMath::RadiansToDegrees(Axis.Y * Angle);
			Sample.PoseTwist = FMath::RadiansToDegrees(FMath::UnwindRadians(Twist.GetTwistAngle(FVector::XAxisVector)));
			Sample.Swing1Limit = Joint.GetAngularSwing1Limit();
			Sample.Swing2Limit = Joint.GetAngularSwing2Limit();
			Sample.TwistLimit = Joint.GetAngularTwistLimit();
			Before.Add(Parent.Inverse() * Child);
		}
		Result.LowestFootBody = UE_BIG_NUMBER;
		for (const TCHAR* Foot : {TEXT("Bip001LFoot"), TEXT("Bip001RFoot")})
		{
			if (const FBodyInstance* Body = Mesh->GetBodyInstance(Foot))
			{
				Result.LowestFootBody = FMath::Min(Result.LowestFootBody, Body->GetBodyBounds().Min.Z);
			}
		}
		const double PelvisBefore = Mesh->GetBoneLocation(TEXT("Bip001Pelvis")).Z;

		Pawn->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
		Step();
		Step();
		for (int32 Index = 0; Index < Result.Joints.Num(); ++Index)
		{
			const FConstraintInstance& Joint = Asset->ConstraintSetup[Index]->DefaultInstance;
			const FQuat After =
				Mesh->GetBoneQuaternion(Joint.ConstraintBone2).Inverse() * Mesh->GetBoneQuaternion(Joint.ConstraintBone1);
			Result.Joints[Index].Snap = FMath::RadiansToDegrees(Before[Index].AngularDistance(After));
		}
		for (int32 Frame = 0; Frame < 30; ++Frame)
		{
			Step();
		}
		Result.PelvisDrop = PelvisBefore - Mesh->GetBoneLocation(TEXT("Bip001Pelvis")).Z;
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			Step();
		}
		Result.RestPelvisHeight = Mesh->GetBoneLocation(TEXT("Bip001Pelvis")).Z;
		Result.RestHeadHeight = Mesh->GetBoneLocation(TEXT("Bip001Head")).Z;
		return Result;
	}

	struct FRunMeasure
	{
		FName PelvisBone;
		FName LeftFootBone;
		float ReferenceSpeed = 0.f;  // 달리기 샘플 속도(메시 단위 cm/s)
		double Speed = 0.0;          // 캡슐 수평 속도(cm/s)
		float LocomotionSpeed = 0.f; // 블렌드 입력(메시 단위 cm/s)
		float PlayRate = 1.f;
		float StrideScale = 1.f;
		double StepsPerSecond = 0.0;  // 더 낮은 발이 바뀌는 횟수. 다리 주기가 빠를수록 크다.
		double PlantedSlide = 0.0;    // 발바닥이 바닥에 붙은 동안 발목이 수평으로 미끄러지는 속도의 중앙값(cm/s)
		double LowestFoot = 0.0;      // 발목 뼈 높이의 최솟값(cm). 바닥면이 0이다.
		double MeanPelvis = 0.0;      // 골반 뼈 높이 평균(cm)
		double MaxPlayRateStep = 0.0; // 출발부터 한 프레임(1/60초) 사이 재생 속도 변화의 최댓값
		double MaxBlendSpeedStep = 0.0; // 같은 구간에서 블렌드 입력 속도 변화의 최댓값(메시 단위 cm/s)
	};

	// 서 있던 Aemeath가 60 FPS로 2초 동안 Input 방향으로 달린다. 뒤 1초가 등속 구간이다.
	// bLegacy는 이 수정 전의 동작이다: 모든 방향의 달리기 샘플을 LocomotionReferenceSpeed로 보고 재생 속도만 올리며,
	// 블렌드 입력이 속도를 바로 따른다.
	FRunMeasure MeasureRun(UCharacterDataAsset* Data, const FVector& Input, bool bLegacy)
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
		UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Mesh->GetAnimInstance());
		FRunMeasure Result;
		if (!Anim)
		{
			return Result;
		}
		Result.PelvisBone = Anim->PelvisBone;
		Result.LeftFootBone = Anim->LeftFootBone;
		Result.ReferenceSpeed = Anim->LocomotionReferenceSpeed;
		if (bLegacy)
		{
			Anim->RunSampleGroundSpeeds.Reset();
			Anim->MaxStrideScale = 1.f;
			Anim->LocomotionInterpolationSpeed = 0.f;
		}
		Fixture.Advance(0.5f);

		constexpr float FrameTime = 1.f / 60.f;
		const FName Feet[] = {TEXT("Bip001LFoot"), TEXT("Bip001RFoot")};
		struct FFrame
		{
			FVector Feet[2];
			double Pelvis = 0.0;
		};
		TArray<FFrame> Steady;
		float LastRate = Anim->LocomotionPlayRate;
		float LastSpeed = Anim->LocomotionSpeed;
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			Pawn->AddMovementInput(Input);
			++GFrameCounter;
			Fixture.World->Tick(LEVELTICK_All, FrameTime);
			Mesh->GetBoneSpaceTransforms();
			Result.MaxPlayRateStep = FMath::Max(Result.MaxPlayRateStep, FMath::Abs(Anim->LocomotionPlayRate - LastRate));
			Result.MaxBlendSpeedStep = FMath::Max(Result.MaxBlendSpeedStep, FMath::Abs(Anim->LocomotionSpeed - LastSpeed));
			LastRate = Anim->LocomotionPlayRate;
			LastSpeed = Anim->LocomotionSpeed;
			if (Frame >= 60)
			{
				FFrame& Sample = Steady.AddDefaulted_GetRef();
				for (int32 Side = 0; Side < 2; ++Side)
				{
					Sample.Feet[Side] = Mesh->GetBoneLocation(Feet[Side]);
				}
				Sample.Pelvis = Mesh->GetBoneLocation(Result.PelvisBone).Z;
			}
		}
		Result.Speed = Pawn->GetVelocity().Size2D();
		Result.LocomotionSpeed = Anim->LocomotionSpeed;
		Result.PlayRate = Anim->LocomotionPlayRate;
		Result.StrideScale = Anim->StrideScale;

		double Lowest[2] = {UE_BIG_NUMBER, UE_BIG_NUMBER};
		double PelvisSum = 0.0;
		for (const FFrame& Sample : Steady)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Lowest[Side] = FMath::Min(Lowest[Side], Sample.Feet[Side].Z);
			}
			PelvisSum += Sample.Pelvis;
		}
		Result.LowestFoot = FMath::Min(Lowest[0], Lowest[1]);
		Result.MeanPelvis = PelvisSum / FMath::Max(Steady.Num(), 1);
		// 발목이 자기 최저 높이에서 1cm 안이면 발바닥이 바닥에 붙은 것으로 본다. 달리기는 두 발이 다 뜨는 구간이
		// 있고, 발뒤꿈치가 들리는 동안에는 발목이 발끝을 축으로 돌아 움직이므로 그 구간은 뺀다.
		TArray<double> Slides;
		int32 Switches = 0;
		for (int32 Index = 1; Index < Steady.Num(); ++Index)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (Steady[Index].Feet[Side].Z < Lowest[Side] + 1.0 && Steady[Index - 1].Feet[Side].Z < Lowest[Side] + 1.0)
				{
					Slides.Add(FVector::Dist2D(Steady[Index].Feet[Side], Steady[Index - 1].Feet[Side]) / FrameTime);
				}
			}
			Switches += (Steady[Index].Feet[0].Z < Steady[Index].Feet[1].Z) !=
				(Steady[Index - 1].Feet[0].Z < Steady[Index - 1].Feet[1].Z);
		}
		Slides.Sort();
		Result.PlantedSlide = Slides.IsEmpty() ? UE_BIG_NUMBER : Slides[Slides.Num() / 2];
		Result.StepsPerSecond = Switches / FMath::Max((Steady.Num() - 1) * FrameTime, UE_KINDA_SMALL_NUMBER);
		return Result;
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
	struct FDeathCase
	{
		float Pitch;
		bool bRunning;
	};
	for (const FDeathCase Case : {FDeathCase{0.f, false}, FDeathCase{60.f, false}, FDeathCase{-60.f, false}, FDeathCase{0.f, true}})
	{
		const FString Label = FString::Printf(TEXT("pitch %.0f%s"), Case.Pitch, Case.bRunning ? TEXT(" running") : TEXT(""));
		const FRagdollStart Start = MeasureRagdollStart(Data, Case.Pitch, Case.bRunning);
		for (const FRagdollJointSample& Joint : Start.Joints)
		{
			if (Case.Pitch == 0.f)
			{
				AddInfo(FString::Printf(TEXT("%s %s pose swing %.0f/%.0f, %.0f/%.0f twist %.0f/%.0f, snap %.1f deg"), *Label,
					*Joint.Joint.ToString(), Joint.PoseSwing1, Joint.Swing1Limit, Joint.PoseSwing2, Joint.Swing2Limit,
					Joint.PoseTwist, Joint.TwistLimit, Joint.Snap));
			}
			TestTrue(FString::Printf(TEXT("%s starts inside its joint limits at %s"), *Joint.Joint.ToString(), *Label),
				Joint.IsInsideLimits(1.0));
		}
		AddInfo(FString::Printf(TEXT("%s: max snap %.1f deg, foot bodies %.1f cm above the floor, pelvis dropped %.1f cm, ")
			TEXT("at rest pelvis %.1f cm head %.1f cm"),
			*Label, Start.MaxSnap(), Start.LowestFootBody, Start.PelvisDrop, Start.RestPelvisHeight, Start.RestHeadHeight));
		TestTrue(FString::Printf(TEXT("No joint jumps over 15 deg in the first ragdoll frames at %s"), *Label),
			Start.MaxSnap() < 15.0);
		TestTrue(FString::Printf(TEXT("Foot bodies start above the floor at %s"), *Label), Start.LowestFootBody > -1.0);
		TestTrue(FString::Printf(TEXT("The body collapses at %s"), *Label), Start.PelvisDrop > 10.0);
	}
	return true;
}
// 이동 속도 600cm/s에서 Aemeath 달리기 클립을 얼마나 빠르게 돌리는지 본다. 수정 전에는 정면 달리기 클립의 땅 속도를
// 공중 구간까지 섞어 257(실제 402)로 잡고 모든 방향을 같은 속도로 봐서, 정면 달리기를 두 배로 돌렸다. 다리가 필요보다
// 1.5배 빨리 움직이고 디딘 발은 뒤로 미끄러졌다. 이제 방향마다 클립의 실제 땅 속도에 맞추고, 그보다 빠른 만큼은
// 보폭 늘리기와 재생 속도가 나눠 맡는다. 수정 전 동작과 나란히 재서 다리 주기, 발 미끄러짐, 출발할 때의 변화를 비교한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatAemeathLocomotionTest, "LatencyCombat.Animation.AemeathLocomotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatAemeathLocomotionTest::RunTest(const FString& Parameters)
{
	using namespace CombatGeneratedContentTests;
	UCharacterDataAsset* Data =
		LoadObject<UCharacterDataAsset>(nullptr, TEXT("/Game/Data/DA_Character_Aemeath.DA_Character_Aemeath"));
	if (!TestNotNull(TEXT("Aemeath character data exists"), Data))
	{
		return false;
	}
	const auto Report = [this](const FString& Name, const FRunMeasure& M)
	{
		AddInfo(FString::Printf(TEXT("%s: speed %.0f cm/s, blend %.1f, play rate %.2f, stride %.2f, %.2f steps/s, ")
			TEXT("planted foot slide %.1f cm/s, lowest ankle %.1f cm, pelvis %.1f cm, max per-frame step: play rate %.3f blend %.1f"),
			*Name, M.Speed, M.LocomotionSpeed, M.PlayRate, M.StrideScale, M.StepsPerSecond, M.PlantedSlide, M.LowestFoot,
			M.MeanPelvis, M.MaxPlayRateStep, M.MaxBlendSpeedStep));
	};
	const FRunMeasure Before = MeasureRun(Data, FVector::ForwardVector, true);
	const FRunMeasure After = MeasureRun(Data, FVector::ForwardVector, false);
	Report(TEXT("Forward, before"), Before);
	Report(TEXT("Forward, now"), After);
	TestEqual(TEXT("Stride warping drops the Aemeath pelvis"), After.PelvisBone, FName(TEXT("Bip001Pelvis")));
	TestEqual(TEXT("Stride warping moves the Aemeath feet"), After.LeftFootBone, FName(TEXT("Bip001LFoot")));
	TestTrue(TEXT("Aemeath runs at full speed"), After.Speed > 550.0);
	TestTrue(TEXT("The old setup doubled the run cycle"), Before.PlayRate > 1.8f);
	TestTrue(TEXT("The forward run cycle plays at most 1.3x"), After.PlayRate < 1.3f);
	TestTrue(TEXT("The legs step at most 70% as often as before"), After.StepsPerSecond < Before.StepsPerSecond * 0.7);
	TestTrue(TEXT("Flat feet stay planted running forward"), After.PlantedSlide < 60.0);
	TestTrue(TEXT("Flat feet slide far less than before"), After.PlantedSlide < Before.PlantedSlide * 0.3);
	TestTrue(TEXT("Feet still reach the floor"), FMath::Abs(After.LowestFoot - Before.LowestFoot) < 2.0);
	TestTrue(TEXT("Play rate rises without per-frame jumps"), After.MaxPlayRateStep < 0.03);

	// 옆·뒤 달리기 클립은 정면보다 느리다. 그만큼 더 늘려 맞추되, 발은 바닥에 붙고 바닥에 닿아야 한다.
	for (const TPair<FVector, const TCHAR*> Move : {TPair<FVector, const TCHAR*>(FVector::RightVector, TEXT("Right")),
			 TPair<FVector, const TCHAR*>(FVector::BackwardVector, TEXT("Back"))})
	{
		const FRunMeasure Other = MeasureRun(Data, Move.Key, false);
		Report(Move.Value, Other);
		TestTrue(FString::Printf(TEXT("%s run keeps flat feet planted"), Move.Value), Other.PlantedSlide < 80.0);
		TestTrue(FString::Printf(TEXT("%s run feet still reach the floor"), Move.Value),
			FMath::Abs(Other.LowestFoot - Before.LowestFoot) < 2.0);
		TestTrue(FString::Printf(TEXT("%s run cycle stays under double speed"), Move.Value), Other.PlayRate < 1.8f);
	}
	return true;
}
// 실제 렌더링하는 -game 실행에서 Aemeath가 맵 위쪽의 빈 바닥을 정면·오른쪽·뒤로 달리는 모습을 따라가며 찍는다.
// 보폭 늘리기와 다리 IK가 무릎을 꺾거나 발을 띄우지 않는지 눈으로 보는 용도다. ForwardBefore는 수정 전 설정이다.
// 실행: UnrealEditor.exe Latency_MultiCombat.uproject /Game/Level/FPSBaseline -game -windowed -ResX=1280 -ResY=720
//       -UseFixedTimeStep -FPS=60 "-ExecCmds=Automation RunTests LatencyCombat.Presentation.RenderedLocomotion;Quit"
//       "-TestExit=Automation Test Queue Empty"
// 화면: Saved/CombatPresentation/Locomotion/<동작>_<번호>.png, 게임 시간 0.05초 간격. 에디터·nullrhi 실행에서는 아무것도 하지 않는다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatRenderedLocomotionTest, "LatencyCombat.Presentation.RenderedLocomotion",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FCombatRenderedLocomotionTest::RunTest(const FString& Parameters)
{
	if (GIsEditor || !FApp::CanEverRender())
	{
		AddInfo(TEXT("렌더링하는 -game 실행에서만 동작합니다."));
		return true;
	}
	struct FMove
	{
		const TCHAR* Name;
		FVector Start;        // 바닥 가운데 기준 출발점. 달리는 캐릭터는 늘 +X를 본다.
		FVector Input;        // 월드 이동 방향
		FVector CameraOffset; // 캐릭터 기준 카메라 위치
		float CameraYaw;      // 캐릭터 기준 카메라 방향
		bool bLegacy;
	};
	struct FState
	{
		TArray<FMove> Moves;
		int32 MoveIndex = 0;
		int32 Stage = 0; // 0 바닥과 카메라, 1 달릴 캐릭터, 2 도움닫기 1초, 3 촬영, 4 마지막 파일 쓰기 대기
		int32 Frames = 0;
		int32 Shots = 0;
		double WallStart = 0.0;
		double WallDone = 0.0;
		TWeakObjectPtr<ACombatCharacter> Runner;
		TWeakObjectPtr<ACameraActor> Camera;
		const FVector Origin = FVector(0.f, 0.f, 20000.f);
		const FString Directory = FPaths::ProjectSavedDir() / TEXT("CombatPresentation/Locomotion");
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	State->Moves = {
		{TEXT("ForwardBefore"), FVector(-1500.f, 0.f, 0.f), FVector::ForwardVector, FVector(0.f, -420.f, 20.f), 90.f, true},
		{TEXT("Forward"), FVector(-1500.f, 0.f, 0.f), FVector::ForwardVector, FVector(0.f, -420.f, 20.f), 90.f, false},
		{TEXT("Right"), FVector(0.f, -1500.f, 0.f), FVector::RightVector, FVector(420.f, 0.f, 20.f), 180.f, false},
		{TEXT("Back"), FVector(1500.f, 0.f, 0.f), FVector::BackwardVector, FVector(0.f, -420.f, 20.f), 90.f, false},
	};
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		const double Wall = FPlatformTime::Seconds();
		State->WallStart = State->WallStart > 0.0 ? State->WallStart : Wall;
		if (Wall - State->WallStart > 120.0)
		{
			AddError(TEXT("달리기 장면을 다 찍기 전에 시간이 지났습니다."));
			return true;
		}
		UWorld* World = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			World = Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay()
				? Context.World() : World;
		}
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC || !PC->GetPawn())
		{
			return false;
		}
		if (State->Stage == 4)
		{
			// 마지막 장면이 렌더링되고 파일로 써진 뒤에 치운다.
			if (Wall - State->WallDone < 1.5)
			{
				return false;
			}
			if (ACombatCharacter* Runner = State->Runner.Get())
			{
				Runner->Destroy();
			}
			PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
			return true;
		}
		if (State->Stage == 0)
		{
			AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(State->Origin - FVector(0.f, 0.f, 10.f), FRotator::ZeroRotator);
			UStaticMeshComponent* FloorMesh = Floor->GetStaticMeshComponent();
			FloorMesh->SetMobility(EComponentMobility::Movable);
			FloorMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			FloorMesh->SetWorldScale3D(FVector(60.f, 60.f, 0.2f));
			FloorMesh->SetCollisionProfileName(TEXT("BlockAll"));
			ACameraActor* Camera = World->SpawnActor<ACameraActor>();
			Camera->GetCameraComponent()->SetFieldOfView(50.f);
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			State->Camera = Camera;
			State->Stage = 1;
			return false;
		}
		const FMove& Move = State->Moves[State->MoveIndex];
		if (State->Stage == 1)
		{
			if (ACombatCharacter* Previous = State->Runner.Get())
			{
				Previous->Destroy();
			}
			const FTransform Spawn(FRotator::ZeroRotator, State->Origin + Move.Start + FVector(0.f, 0.f, 100.f));
			ACombatCharacter* Runner = World->SpawnActorDeferred<ACombatCharacter>(ACombatCharacter::StaticClass(), Spawn,
				nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Runner->CharacterData =
				LoadObject<UCharacterDataAsset>(nullptr, TEXT("/Game/Data/DA_Character_Aemeath.DA_Character_Aemeath"));
			Runner->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			UGameplayStatics::FinishSpawningActor(Runner, Spawn);
			Runner->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Runner->GetMesh()->GetAnimInstance());
			if (Anim && Move.bLegacy)
			{
				Anim->RunSampleGroundSpeeds.Reset();
				Anim->MaxStrideScale = 1.f;
				Anim->LocomotionInterpolationSpeed = 0.f;
			}
			ACameraActor* Camera = State->Camera.Get();
			Camera->AttachToActor(Runner, FAttachmentTransformRules::KeepRelativeTransform);
			Camera->SetActorRelativeLocation(Move.CameraOffset);
			Camera->SetActorRelativeRotation(FRotator(-4.f, Move.CameraYaw, 0.f));
			PC->SetViewTargetWithBlend(Camera, 0.f);
			State->Runner = Runner;
			State->Stage = 2;
			State->Frames = 0;
			State->Shots = 0;
			return false;
		}
		ACombatCharacter* Runner = State->Runner.Get();
		if (!Runner)
		{
			AddError(TEXT("달리는 캐릭터가 사라졌습니다."));
			return true;
		}
		Runner->SetActorRotation(FRotator::ZeroRotator);
		Runner->AddMovementInput(Move.Input);
		++State->Frames;
		// -UseFixedTimeStep -FPS=60이면 60프레임이 1초, 3프레임이 0.05초다.
		if (State->Stage == 2)
		{
			State->Stage = State->Frames >= 60 ? 3 : 2;
			State->Frames = State->Stage == 3 ? 0 : State->Frames;
			return false;
		}
		if (State->Frames % 3 != 1)
		{
			return false;
		}
		FScreenshotRequest::RequestScreenshot(
			State->Directory / FString::Printf(TEXT("%s_%02d.png"), Move.Name, State->Shots), false, false);
		if (++State->Shots < 16)
		{
			return false;
		}
		if (const UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Runner->GetMesh()->GetAnimInstance()))
		{
			AddInfo(FString::Printf(TEXT("%s: speed %.0f cm/s, play rate %.2f, stride %.2f"), Move.Name,
				Runner->GetVelocity().Size2D(), Anim->LocomotionPlayRate, Anim->StrideScale));
		}
		if (++State->MoveIndex < State->Moves.Num())
		{
			State->Stage = 1;
			return false;
		}
		State->Stage = 4;
		State->WallDone = Wall;
		return false;
	}));
	return true;
}
#endif
