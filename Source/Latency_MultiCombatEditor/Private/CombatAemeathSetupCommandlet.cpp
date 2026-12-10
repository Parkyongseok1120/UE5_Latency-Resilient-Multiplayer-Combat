#include "CombatAemeathSetupCommandlet.h"
#include "CombatEditorAssetUtils.h"

#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/CombatAnimInstance.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/SkeletalMeshActor.h"
#include "Character/TrueSyncCharacterLookAsset.h"
#include "CombatCharacter.h"
#include "CombatPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/UCharacterDataAsset.h"
#include "Data/UWeaponDataAsset.h"
#include "EdGraph/EdGraph.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EdGraphSchema_K2.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "K2Node_VariableGet.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MeshUtilitiesCommon.h"
#include "MeshUtilitiesEngine.h"
#include "PhysicsAssetUtils.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PreviewScene.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogCombatAemeath, Log, All);

namespace CombatAemeathSetup
{
	using CombatEditorAssets::CompileBlueprint;
	using CombatEditorAssets::LoadExisting;
	using CombatEditorAssets::SaveAsset;

	const FString SourceFolder = TEXT("/Game/01_Character/99_Test/MyDaughter");
	const FString AnimationFolder = SourceFolder / TEXT("Animations");
	const FString OutputFolder = TEXT("/Game/Characters/Aemeath");
	const FString DataFolder = TEXT("/Game/Data");

	const FName GripSocketName = TEXT("HandGrip_R");
	const FName RightHandBone = TEXT("Bip001RHand");
	const FName LeftHandBone = TEXT("Bip001LHand");
	// 원본 게임에서 무기를 붙이던 본. 오른손(02)이 손잡이, 왼손(01)이 총열 아래를 받친다.
	const FName RightWeaponPropBone = TEXT("WeaponProp02");
	const FName LeftWeaponPropBone = TEXT("WeaponProp01");
	const FName HeadBone = TEXT("Bip001Head");
	const FName LeftFootBone = TEXT("Bip001LFoot");
	const FName RightFootBone = TEXT("Bip001RFoot");
	// 캐릭터 데이터의 메시 회전과 같아야 한다. 에이메스도 마네킹처럼 메시 +Y가 정면이다.
	const FRotator MeshRotation(0.f, -90.f, 0.f);

	struct FDirectionSample
	{
		const TCHAR* Suffix;
		float Direction;
	};

	// 0 정면, 90 오른쪽, -90 왼쪽, ±180 뒤.
	const FDirectionSample Directions[] = {
		{TEXT("B"), -180.f}, {TEXT("BL"), -135.f}, {TEXT("L"), -90.f}, {TEXT("FL"), -45.f}, {TEXT("F"), 0.f},
		{TEXT("FR"), 45.f}, {TEXT("R"), 90.f}, {TEXT("BR"), 135.f}, {TEXT("B"), 180.f},
	};

	UAnimSequence* LoadAnimation(const FString& Name)
	{
		UAnimSequence* Sequence = LoadExisting<UAnimSequence>(AnimationFolder, Name);
		UE_CLOG(!Sequence, LogCombatAemeath, Error, TEXT("애니메이션이 없습니다: %s/%s"), *AnimationFolder, *Name);
		return Sequence;
	}

	// 애니메이션의 Time 시점 본 트랜스폼을 메시 컴포넌트 공간으로 구한다.
	bool SampleComponentSpace(const UAnimSequence* Sequence, FName BoneName, double Time, FTransform& OutTransform)
	{
		const FReferenceSkeleton& Skeleton = Sequence->GetSkeleton()->GetReferenceSkeleton();
		int32 Bone = Skeleton.FindBoneIndex(BoneName);
		if (Bone == INDEX_NONE)
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("%s에 %s 본이 없습니다."), *Sequence->GetName(), *BoneName.ToString());
			return false;
		}
		const FAnimExtractContext Context(Time);
		OutTransform = FTransform::Identity;
		for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			FTransform Local;
			Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), Context, false);
			OutTransform = OutTransform * Local;
		}
		return !OutTransform.ContainsNaN();
	}

	// 제자리 이동 애니메이션의 이동 속도. 발바닥이 바닥에 붙은 동안(발 높이가 그 발의 최저 높이에서 0.5cm 안)
	// 발이 뒤로 미끄러지는 수평 속도의 중앙값이다. 더 낮은 발 전체로 재면 달리기는 두 발이 다 뜬 구간과 발뒤꿈치가
	// 들리는 구간이 섞여 실제보다 훨씬 느리게 나온다(정면 달리기 257 대 402).
	float EstimateLocomotionSpeed(const UAnimSequence* Sequence)
	{
		const double Length = Sequence->GetPlayLength();
		constexpr int32 Steps = 120;
		TArray<float> Speeds;
		for (const FName Foot : {LeftFootBone, RightFootBone})
		{
			TArray<FVector> Path;
			double Lowest = UE_BIG_NUMBER;
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				FTransform Transform;
				if (!SampleComponentSpace(Sequence, Foot, Length * Step / Steps, Transform))
				{
					return 0.f;
				}
				Path.Add(Transform.GetLocation());
				Lowest = FMath::Min(Lowest, Transform.GetLocation().Z);
			}
			for (int32 Step = 1; Step <= Steps; ++Step)
			{
				if (Path[Step - 1].Z < Lowest + 0.5 && Path[Step].Z < Lowest + 0.5)
				{
					Speeds.Add(static_cast<float>(FVector::Dist2D(Path[Step], Path[Step - 1]) / (Length / Steps)));
				}
			}
		}
		Speeds.Sort();
		return Speeds.IsEmpty() ? 0.f : Speeds[Speeds.Num() / 2];
	}

	// 방향마다 달리기 클립이 실제로 지나가는 땅 속도. 뒤로 달리기는 같은 주기에 정면 달리기의 절반쯤만 간다.
	bool MeasureRunSpeeds(TArray<FCombatDirectionalSpeed>& OutSpeeds)
	{
		OutSpeeds.Reset();
		for (const FDirectionSample& Sample : Directions)
		{
			const UAnimSequence* Run = LoadAnimation(FString::Printf(TEXT("A_Aemeath_RifleRun_%s"), Sample.Suffix));
			const float Speed = Run ? EstimateLocomotionSpeed(Run) : 0.f;
			if (Speed < 10.f)
			{
				UE_LOG(LogCombatAemeath, Error, TEXT("달리기 %s 속도 측정값이 이상합니다: %.1f"), Sample.Suffix, Speed);
				return false;
			}
			UE_LOG(LogCombatAemeath, Display, TEXT("달리기 %s(%.0f도) 땅 속도 %.1f cm/s"), Sample.Suffix, Sample.Direction, Speed);
			OutSpeeds.Emplace(Sample.Direction, Speed);
		}
		return true;
	}

	FTransform ReferenceComponentSpace(const USkeletalMesh* Mesh, FName BoneName)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		FTransform Result = FTransform::Identity;
		for (int32 Bone = Skeleton.FindBoneIndex(BoneName); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			Result = Result * Skeleton.GetRefBonePose()[Bone];
		}
		return Result;
	}

	struct FGripResult
	{
		FTransform SocketInHand;
		FRotator ReferenceAimRotation;
	};

	// 기본 무기가 에이메스 Idle 자세에서 원본 무기 위치(WeaponProp02 → WeaponProp01 방향, 위쪽은 +Z)에 오도록
	// 오른손 소켓을 계산한다. 손목에서 무기까지의 거리는 마네킹 HandGrip_R과 같게 둔다.
	bool ComputeGrip(const UAnimSequence* Idle, const UCharacterDataAsset* MannequinData, FGripResult& OutResult)
	{
		FTransform Hand, RightProp, LeftProp;
		if (!SampleComponentSpace(Idle, RightHandBone, 0.0, Hand) ||
			!SampleComponentSpace(Idle, RightWeaponPropBone, 0.0, RightProp) ||
			!SampleComponentSpace(Idle, LeftWeaponPropBone, 0.0, LeftProp))
		{
			return false;
		}
		const UWeaponDataAsset* Weapon = MannequinData->DefaultWeapon.LoadSynchronous();
		const USkeletalMesh* WeaponMesh = Weapon ? Weapon->WeaponSkeletalMesh.LoadSynchronous() : nullptr;
		const USkeletalMesh* MannequinMesh = MannequinData->CharacterSkelMesh.LoadSynchronous();
		const USkeletalMeshSocket* MannequinGrip = MannequinMesh ? MannequinMesh->FindSocket(GripSocketName) : nullptr;
		const USkeletalMeshSocket* Muzzle = WeaponMesh ? WeaponMesh->FindSocket(Weapon->MuzzleSocketName) : nullptr;
		if (!MannequinGrip || !Muzzle)
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("기본 무기 Muzzle 소켓이나 마네킹 %s 소켓을 찾지 못했습니다."),
				*GripSocketName.ToString());
			return false;
		}

		// 무기 컴포넌트 공간: 총구 소켓 X가 총열, Z가 위쪽.
		const FTransform MuzzleInWeapon =
			Muzzle->GetSocketLocalTransform() * ReferenceComponentSpace(WeaponMesh, Muzzle->BoneName);
		const FTransform WeaponOffset(Weapon->ThirdPersonRotationOffset, Weapon->ThirdPersonLocationOffset);
		const FVector WristInWeapon =
			(WeaponOffset * MannequinGrip->GetSocketLocalTransform()).Inverse().GetLocation();

		const FVector Barrel = (LeftProp.GetLocation() - RightProp.GetLocation()).GetSafeNormal();
		if (Barrel.IsNearlyZero())
		{
			return false;
		}
		const FQuat TargetFrame = FRotationMatrix::MakeFromXZ(Barrel, FVector::UpVector).ToQuat();
		const FQuat WeaponRotation = TargetFrame * MuzzleInWeapon.GetRotation().Inverse();
		const FTransform WeaponInMesh(
			WeaponRotation, Hand.GetLocation() - WeaponRotation.RotateVector(WristInWeapon));
		const FTransform SocketInMesh = WeaponOffset.Inverse() * WeaponInMesh;

		OutResult.SocketInHand = SocketInMesh.GetRelativeTransform(Hand);
		OutResult.SocketInHand.SetScale3D(FVector::OneVector);
		OutResult.ReferenceAimRotation = MeshRotation.RotateVector(Barrel).Rotation();
		OutResult.ReferenceAimRotation.Roll = 0.f;
		UE_LOG(LogCombatAemeath, Display,
			TEXT("그립: 소켓 %s, 무기 원점과 WeaponProp02 거리 %.1f cm, 기준 조준 %s"),
			*OutResult.SocketInHand.ToHumanReadableString(),
			FVector::Distance(WeaponInMesh.GetLocation(), RightProp.GetLocation()),
			*OutResult.ReferenceAimRotation.ToString());
		return true;
	}

	void AddGripSocket(USkeleton* Skeleton, const FGripResult& Grip)
	{
		if (Skeleton->FindSocket(GripSocketName))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("%s에 %s 소켓이 이미 있어 그대로 둡니다."), *Skeleton->GetName(),
				*GripSocketName.ToString());
			return;
		}
		Skeleton->Modify();
		USkeletalMeshSocket* Socket = NewObject<USkeletalMeshSocket>(Skeleton, NAME_None, RF_Transactional);
		Socket->SocketName = GripSocketName;
		Socket->BoneName = RightHandBone;
		Socket->RelativeLocation = Grip.SocketInHand.GetLocation();
		Socket->RelativeRotation = Grip.SocketInHand.Rotator();
		Socket->RelativeScale = FVector::OneVector;
		Skeleton->Sockets.Add(Socket);
		SaveAsset(Skeleton);
	}

	void SetBlendParameter(UBlendSpace* BlendSpace, int32 Axis, const TCHAR* Name, float Min, float Max, int32 Grid, bool bWrap)
	{
		FStructProperty* Property = FindFProperty<FStructProperty>(UBlendSpace::StaticClass(), TEXT("BlendParameters"));
		check(Property && Axis < Property->ArrayDim);
		FBlendParameter& Parameter = *Property->ContainerPtrToValuePtr<FBlendParameter>(BlendSpace, Axis);
		Parameter.DisplayName = Name;
		Parameter.Min = Min;
		Parameter.Max = Max;
		Parameter.GridNum = Grid;
		Parameter.bSnapToGrid = false;
		Parameter.bWrapInput = bWrap;
	}

	struct FLocomotionSpeeds
	{
		float Walk = 0.f;
		float Run = 0.f;
	};

	UBlendSpace* CreateBlendSpace(USkeleton* Skeleton, UAnimSequence* Idle, FLocomotionSpeeds& OutSpeeds)
	{
		const FString Name = TEXT("BS_Aemeath_RifleLocomotion");
		UAnimSequence* WalkForward = LoadAnimation(TEXT("A_Aemeath_RifleWalk_F"));
		UAnimSequence* RunForward = LoadAnimation(TEXT("A_Aemeath_RifleRun_F"));
		if (!WalkForward || !RunForward)
		{
			return nullptr;
		}
		OutSpeeds.Walk = EstimateLocomotionSpeed(WalkForward);
		OutSpeeds.Run = EstimateLocomotionSpeed(RunForward);
		UE_LOG(LogCombatAemeath, Display, TEXT("측정한 이동 속도: 걷기 %.1f, 달리기 %.1f cm/s"), OutSpeeds.Walk, OutSpeeds.Run);
		if (OutSpeeds.Walk < 10.f || OutSpeeds.Run <= OutSpeeds.Walk)
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("이동 속도 측정값이 이상합니다."));
			return nullptr;
		}
		if (UBlendSpace* Existing = LoadExisting<UBlendSpace>(OutputFolder, Name))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("기존 블렌드스페이스 사용: %s"), *Existing->GetPathName());
			return Existing;
		}

		UPackage* Package = CreatePackage(*(OutputFolder / Name));
		UBlendSpace* BlendSpace = NewObject<UBlendSpace>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
		BlendSpace->SetSkeleton(Skeleton);
		SetBlendParameter(BlendSpace, 0, TEXT("Direction"), -180.f, 180.f, 8, true);
		SetBlendParameter(BlendSpace, 1, TEXT("Speed"), 0.f, OutSpeeds.Run, 4, false);
		for (const FDirectionSample& Sample : Directions)
		{
			UAnimSequence* Walk = LoadAnimation(FString::Printf(TEXT("A_Aemeath_RifleWalk_%s"), Sample.Suffix));
			UAnimSequence* Run = LoadAnimation(FString::Printf(TEXT("A_Aemeath_RifleRun_%s"), Sample.Suffix));
			if (!Walk || !Run)
			{
				return nullptr;
			}
			BlendSpace->AddSample(Idle, FVector(Sample.Direction, 0.f, 0.f));
			BlendSpace->AddSample(Walk, FVector(Sample.Direction, OutSpeeds.Walk, 0.f));
			BlendSpace->AddSample(Run, FVector(Sample.Direction, OutSpeeds.Run, 0.f));
		}
		BlendSpace->ValidateSampleData();
		// 런타임은 저장된 삼각분할(BlendSpaceData)만 읽는다. 에디터처럼 다시 계산하지 않으면 바인드 포즈가 나온다.
		BlendSpace->ResampleData();
		TArray<FBlendSampleData> IdleWeights;
		int32 CachedTriangle = INDEX_NONE;
		if (!BlendSpace->GetSamplesFromBlendInput(FVector::ZeroVector, IdleWeights, CachedTriangle, false) ||
			IdleWeights.IsEmpty())
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("%s가 정지 입력에서 샘플을 찾지 못합니다."), *Name);
			return nullptr;
		}
		BlendSpace->PostEditChange();
		FAssetRegistryModule::AssetCreated(BlendSpace);
		SaveAsset(BlendSpace);
		return BlendSpace;
	}

	UEdGraphPin* VariablePin(UEdGraph* Graph, FName Member, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
		UK2Node_VariableGet* Get = Creator.CreateNode();
		Get->VariableReference.SetSelfMember(Member);
		Get->NodePosX = X;
		Get->NodePosY = Y;
		Creator.Finalize();
		UEdGraphPin* Pin = Get->FindPin(Member, EGPD_Output);
		UE_CLOG(!Pin, LogCombatAemeath, Error, TEXT("%s 변수 노드를 만들지 못했습니다."), *Member.ToString());
		return Pin;
	}

	bool Connect(UEdGraph* Graph, UEdGraphPin* From, UEdGraphPin* To)
	{
		const bool bConnected = From && To && Graph->GetSchema()->TryCreateConnection(From, To);
		UE_CLOG(!bConnected, LogCombatAemeath, Error, TEXT("연결 실패: %s -> %s"),
			From ? *From->GetName() : TEXT("(없음)"), To ? *To->GetName() : TEXT("(없음)"));
		return bConnected;
	}

	// AnimGraph: Direction/Speed/재생 속도 → 블렌드스페이스 → DefaultSlot → 출력 포즈.
	bool BuildAnimGraph(UAnimBlueprint* Blueprint, UBlendSpace* BlendSpace)
	{
		UEdGraph* Graph = nullptr;
		for (UEdGraph* Candidate : Blueprint->FunctionGraphs)
		{
			if (Candidate->GetFName() == UEdGraphSchema_K2::GN_AnimGraph)
			{
				Graph = Candidate;
			}
		}
		UAnimGraphNode_Root* Root = nullptr;
		if (Graph)
		{
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				Root = Root ? Root : Cast<UAnimGraphNode_Root>(Node);
			}
		}
		if (!Root)
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("%s에 AnimGraph 출력 노드가 없습니다."), *Blueprint->GetName());
			return false;
		}

		// FAnimNode_BlendSpacePlayer의 좌표·재생 속도 멤버는 private이라 핀 이름으로 찾는다.
		const FName PlayRatePin = TEXT("PlayRate");
		FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> PlayerCreator(*Graph);
		UAnimGraphNode_BlendSpacePlayer* Player = PlayerCreator.CreateNode();
		Player->Node.SetBlendSpace(BlendSpace);
		Player->NodePosX = Root->NodePosX - 560;
		Player->NodePosY = Root->NodePosY;
		PlayerCreator.Finalize();
		for (FOptionalPinFromProperty& OptionalPin : Player->ShowPinForProperties)
		{
			if (OptionalPin.PropertyName == PlayRatePin)
			{
				OptionalPin.bShowPin = true;
			}
		}
		Player->ReconstructNode();

		FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
		UAnimGraphNode_Slot* Slot = SlotCreator.CreateNode();
		Slot->Node.SlotName = TEXT("DefaultSlot");
		Slot->NodePosX = Root->NodePosX - 260;
		Slot->NodePosY = Root->NodePosY;
		SlotCreator.Finalize();

		const int32 VariableX = Player->NodePosX - 300;
		bool bConnected = Connect(Graph,
			VariablePin(Graph, GET_MEMBER_NAME_CHECKED(UCombatAnimInstance, MoveDirection), VariableX, Player->NodePosY),
			Player->FindPin(TEXT("X"), EGPD_Input));
		bConnected &= Connect(Graph,
			VariablePin(Graph, GET_MEMBER_NAME_CHECKED(UCombatAnimInstance, LocomotionSpeed), VariableX, Player->NodePosY + 60),
			Player->FindPin(TEXT("Y"), EGPD_Input));
		bConnected &= Connect(Graph,
			VariablePin(Graph, GET_MEMBER_NAME_CHECKED(UCombatAnimInstance, LocomotionPlayRate), VariableX,
				Player->NodePosY + 120),
			Player->FindPin(PlayRatePin, EGPD_Input));
		bConnected &= Connect(Graph, Player->FindPin(TEXT("Pose"), EGPD_Output), Slot->FindPin(TEXT("Source"), EGPD_Input));
		bConnected &= Connect(Graph, Slot->FindPin(TEXT("Pose"), EGPD_Output), Root->FindPin(TEXT("Result"), EGPD_Input));
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		return bConnected;
	}

	// 달리기 샘플보다 빠른 이동은 보폭 늘리기와 재생 속도가 나눠 맡는다. 보폭은 이 다리로 늘린다.
	// 기존 AnimBP에도 적용하며, 바뀐 것이 있을 때만 저장한다.
	bool ConfigureLocomotionDefaults(UAnimBlueprint* Blueprint, const TArray<FCombatDirectionalSpeed>& RunSpeeds)
	{
		UCombatAnimInstance* Defaults = Blueprint->GeneratedClass->GetDefaultObject<UCombatAnimInstance>();
		const auto SameSpeeds = [&]()
		{
			if (Defaults->RunSampleGroundSpeeds.Num() != RunSpeeds.Num())
			{
				return false;
			}
			for (int32 Index = 0; Index < RunSpeeds.Num(); ++Index)
			{
				if (!FMath::IsNearlyEqual(Defaults->RunSampleGroundSpeeds[Index].Direction, RunSpeeds[Index].Direction) ||
					!FMath::IsNearlyEqual(Defaults->RunSampleGroundSpeeds[Index].Speed, RunSpeeds[Index].Speed, 0.05f))
				{
					return false;
				}
			}
			return true;
		};
		if (SameSpeeds() && Defaults->PelvisBone == TEXT("Bip001Pelvis") && Defaults->LeftFootBone == LeftFootBone &&
			Defaults->RightFootBone == RightFootBone)
		{
			return false;
		}
		Defaults->Modify();
		Defaults->RunSampleGroundSpeeds = RunSpeeds;
		Defaults->PelvisBone = TEXT("Bip001Pelvis");
		Defaults->LeftFootBone = LeftFootBone;
		Defaults->RightFootBone = RightFootBone;
		return true;
	}

	void ConfigureAnimDefaults(UAnimBlueprint* Blueprint, const FGripResult& Grip, float RunSpeed)
	{
		UCombatAnimInstance* Defaults = Blueprint->GeneratedClass->GetDefaultObject<UCombatAnimInstance>();
		Defaults->Modify();
		Defaults->RightHandBone = RightHandBone;
		Defaults->LeftHandBone = LeftHandBone;
		Defaults->ReferenceAimRotation = Grip.ReferenceAimRotation;
		Defaults->LocomotionReferenceSpeed = RunSpeed;
		// 공용 라이플은 마네킹 체형 기준이라 에이메스 왼팔로는 손잡이에 약 3cm 모자란다. 그만큼만 늘어나게 둔다.
		Defaults->LeftArmMaxStretch = 1.1f;
		// 이 리그의 쇄골은 Spine2 아래에 있다. 팔까지의 누적 가중치(0.25+0.25+0.3+0.2)와
		// 머리까지의 누적 가중치(0.8+0.1+0.1)가 모두 1이어서 총열과 시선이 조준 피치를 그대로 따른다.
		Defaults->AimBones = {{TEXT("Bip001Spine"), 0.25f}, {TEXT("Bip001Spine1"), 0.25f}, {TEXT("Bip001Spine2"), 0.30f},
			{TEXT("Bip001LClavicle"), 0.20f}, {TEXT("Bip001RClavicle"), 0.20f}, {TEXT("Bip001Neck"), 0.10f},
			{TEXT("Bip001Head"), 0.10f}};
	}

	UClass* CreateAnimBlueprint(USkeleton* Skeleton, USkeletalMesh* Mesh, UBlendSpace* BlendSpace, const FGripResult& Grip,
		float RunSpeed, const TArray<FCombatDirectionalSpeed>& RunSpeeds)
	{
		const FString Name = TEXT("ABP_Aemeath_Rifle");
		if (UAnimBlueprint* Existing = LoadExisting<UAnimBlueprint>(OutputFolder, Name))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("기존 AnimBP 사용: %s"), *Existing->GetPathName());
			if (ConfigureLocomotionDefaults(Existing, RunSpeeds))
			{
				UE_LOG(LogCombatAemeath, Display, TEXT("기존 AnimBP의 방향별 달리기 속도와 다리 본을 갱신했습니다."));
				SaveAsset(Existing);
			}
			return Existing->GeneratedClass;
		}
		UPackage* Package = CreatePackage(*(OutputFolder / Name));
		UAnimBlueprint* Blueprint = CastChecked<UAnimBlueprint>(FKismetEditorUtilities::CreateBlueprint(
			UCombatAnimInstance::StaticClass(), Package, FName(*Name), BPTYPE_Normal, UAnimBlueprint::StaticClass(),
			UAnimBlueprintGeneratedClass::StaticClass()));
		Blueprint->TargetSkeleton = Skeleton;
		Blueprint->SetPreviewMesh(Mesh);
		FAssetRegistryModule::AssetCreated(Blueprint);
		if (!BuildAnimGraph(Blueprint, BlendSpace) || !CompileBlueprint(Blueprint))
		{
			return nullptr;
		}
		ConfigureAnimDefaults(Blueprint, Grip, RunSpeed);
		ConfigureLocomotionDefaults(Blueprint, RunSpeeds);
		SaveAsset(Blueprint);
		return Blueprint->GeneratedClass;
	}

	UCharacterDataAsset* CreateCharacterData(const UCharacterDataAsset* Mannequin, USkeletalMesh* Mesh, UClass* AnimClass)
	{
		const FString Name = TEXT("DA_Character_Aemeath");
		if (UCharacterDataAsset* Existing = LoadExisting<UCharacterDataAsset>(DataFolder, Name))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("%s가 이미 있어 그대로 둡니다."), *Name);
			return Existing;
		}
		UTrueSyncCharacterLookAsset* Look = LoadObject<UTrueSyncCharacterLookAsset>(
			nullptr, TEXT("/Game/00_Gameplay/03_DataAsset/02_Shading/DA_CharacterLook_Aemeath.DA_CharacterLook_Aemeath"));
		UE_CLOG(!Look, LogCombatAemeath, Warning, TEXT("DA_CharacterLook_Aemeath가 없어 툰 룩 없이 만듭니다."));

		// 능력치와 기본 무기는 마네킹과 같게 둔다. 지연 실험의 이동 속도와 무기 조건이 바뀌지 않게 하기 위해서다.
		UPackage* Package = CreatePackage(*(DataFolder / Name));
		UCharacterDataAsset* Data = DuplicateObject<UCharacterDataAsset>(Mannequin, Package, FName(*Name));
		Data->SetFlags(RF_Public | RF_Standalone | RF_Transactional);
		Data->CharacterName = FText::FromString(TEXT("Aemeath"));
		Data->CharacterSkelMesh = Mesh;
		Data->CharacterAnimClass = AnimClass;
		Data->MeshLocationOffset = FVector(0.f, 0.f, -90.f);
		Data->MeshRotationOffset = MeshRotation;
		Data->TeamColorParameterName = NAME_None;
		Data->WeaponAttachSocketName = GripSocketName;
		Data->LookAsset = Look;
		FAssetRegistryModule::AssetCreated(Data);
		return SaveAsset(Data) ? Data : nullptr;
	}

	// 메시 원점(발)에서 정수리까지의 높이. 머리 본이 주로 움직이는 정점만 본다. 헤일로·머리 장식은
	// 별도 본이라 빠진다.
	float MeasureHeadTop(USkeletalMesh* Mesh)
	{
		TArray<FBoneVertInfo> Infos;
		FMeshUtilitiesEngine::CalcBoneVertInfos(Mesh, Infos, true, 0);
		const int32 Head = Mesh->GetRefSkeleton().FindBoneIndex(HeadBone);
		if (!Infos.IsValidIndex(Head) || Infos[Head].Positions.IsEmpty())
		{
			return 0.f;
		}
		const FTransform HeadInMesh = ReferenceComponentSpace(Mesh, HeadBone);
		double Top = -UE_BIG_NUMBER;
		for (const FVector3f& Position : Infos[Head].Positions)
		{
			Top = FMath::Max(Top, HeadInMesh.TransformPosition(FVector(Position)).Z);
		}
		return static_cast<float>(Top);
	}

	// 캡슐이 히트박스이고 1인칭 카메라 높이도 공용이라, 몸을 키워 정수리를 캡슐 꼭대기에 맞춘다.
	// 무기는 WeaponPresentationComponent가 원래 크기로 되돌린다. 이미 1이 아닌 값이 있으면 손대지 않는다.
	bool FitBodyToCapsule(UCharacterDataAsset* Data, USkeletalMesh* Mesh)
	{
		if (!FMath::IsNearlyEqual(Data->MeshScale, 1.f))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("%s의 MeshScale %.3f를 그대로 둡니다."), *Data->GetName(), Data->MeshScale);
			return true;
		}
		const float Top = MeasureHeadTop(Mesh);
		const float HalfHeight = GetDefault<ACombatCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		const float Scale = (HalfHeight - static_cast<float>(Data->MeshLocationOffset.Z)) / Top;
		if (Top < 50.f || !FMath::IsFinite(Scale) || Scale < 0.5f || Scale > 2.f)
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("키 측정값이 이상합니다: 정수리 %.1f cm"), Top);
			return false;
		}
		UE_LOG(LogCombatAemeath, Display, TEXT("키 %.1f cm, 캡슐 높이에 맞춰 %.3f배"), Top, Scale);
		Data->Modify();
		Data->MeshScale = Scale;
		return SaveAsset(Data);
	}

	// 래그돌 바디를 만들 Biped 본. 마네킹 PA처럼 몸통·머리·팔다리만 둔다.
	// Along은 관절의 비틀림 축이 향할 다음 본이다. 없으면 Biped 자식 본들의 평균 방향을 쓴다.
	// 나머지는 애니메이션 범위가 좁더라도 쓰러질 때 허용할 최소 반각(도)이다.
	// 팔꿈치와 무릎은 보조 스윙을 작게 둬 경첩처럼 한 방향으로만 굽게 한다.
	struct FRagdollBone
	{
		const TCHAR* Bone;
		const TCHAR* Along;
		float Swing;
		float MinorSwing;
		float Twist;
	};
	const FRagdollBone RagdollBones[] = {
		{TEXT("Bip001Pelvis"), nullptr, 0.f, 0.f, 0.f},
		{TEXT("Bip001Spine"), TEXT("Bip001Spine1"), 20.f, 15.f, 15.f},
		{TEXT("Bip001Spine1"), TEXT("Bip001Spine2"), 20.f, 15.f, 15.f},
		{TEXT("Bip001Spine2"), TEXT("Bip001Neck"), 20.f, 15.f, 15.f},
		{TEXT("Bip001Neck"), TEXT("Bip001Head"), 30.f, 25.f, 30.f},
		{TEXT("Bip001Head"), nullptr, 35.f, 25.f, 45.f},
		{TEXT("Bip001LUpperArm"), TEXT("Bip001LForearm"), 75.f, 50.f, 45.f},
		{TEXT("Bip001LForearm"), TEXT("Bip001LHand"), 70.f, 5.f, 35.f},
		{TEXT("Bip001LHand"), nullptr, 45.f, 25.f, 20.f},
		{TEXT("Bip001RUpperArm"), TEXT("Bip001RForearm"), 75.f, 50.f, 45.f},
		{TEXT("Bip001RForearm"), TEXT("Bip001RHand"), 70.f, 5.f, 35.f},
		{TEXT("Bip001RHand"), nullptr, 45.f, 25.f, 20.f},
		{TEXT("Bip001LThigh"), TEXT("Bip001LCalf"), 60.f, 30.f, 20.f},
		{TEXT("Bip001LCalf"), TEXT("Bip001LFoot"), 65.f, 5.f, 10.f},
		{TEXT("Bip001LFoot"), nullptr, 30.f, 15.f, 10.f},
		{TEXT("Bip001RThigh"), TEXT("Bip001RCalf"), 60.f, 30.f, 20.f},
		{TEXT("Bip001RCalf"), TEXT("Bip001RFoot"), 65.f, 5.f, 10.f},
		{TEXT("Bip001RFoot"), nullptr, 30.f, 15.f, 10.f},
	};
	// 애니메이션에서 본 범위 밖으로 더 허용하는 각도.
	constexpr double JointMarginDegrees = 10.0;
	constexpr double MaxJointLimitDegrees = 150.0;

	// 관절 한계를 맞출 자세들. 바인드 포즈와 로코모션 블렌드 스페이스의 모든 클립을 고르게 샘플링한다.
	// 각 자세는 메시 본 순서의 로컬 트랜스폼이다.
	TArray<TArray<FTransform>> SampleRagdollPoses(const USkeletalMesh* Mesh, const UBlendSpace* Locomotion)
	{
		const FReferenceSkeleton& MeshBones = Mesh->GetRefSkeleton();
		const FReferenceSkeleton& SkeletonBones = Mesh->GetSkeleton()->GetReferenceSkeleton();
		TArray<int32> SkeletonIndex;
		for (int32 Bone = 0; Bone < MeshBones.GetRawBoneNum(); ++Bone)
		{
			SkeletonIndex.Add(SkeletonBones.FindBoneIndex(MeshBones.GetBoneName(Bone)));
		}
		TArray<TArray<FTransform>> Poses;
		Poses.Add(MeshBones.GetRefBonePose());
		TSet<const UAnimSequence*> Sampled;
		for (const FBlendSample& Sample : Locomotion->GetBlendSamples())
		{
			const UAnimSequence* Sequence = Sample.Animation.Get();
			if (!Sequence || Sampled.Contains(Sequence))
			{
				continue;
			}
			Sampled.Add(Sequence);
			constexpr int32 Steps = 16;
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const FAnimExtractContext Context(Sequence->GetPlayLength() * Step / Steps);
				TArray<FTransform>& Pose = Poses.Add_GetRef(MeshBones.GetRefBonePose());
				for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
				{
					if (SkeletonIndex[Bone] != INDEX_NONE)
					{
						Sequence->GetBoneTransform(Pose[Bone], FSkeletonPoseBoneIndex(SkeletonIndex[Bone]), Context, false);
					}
				}
			}
		}
		return Poses;
	}

	// 게임에서 실제로 보이는 자세. 클립 자세 위에 조준 보정(척추 회전)과 왼손 IK가 더해지므로 클립만으로 맞춘
	// 관절 한계 밖으로 나갈 수 있다. 사망 순간의 자세가 한계 밖이면 래그돌 첫 프레임에 솔버가 관절을 꺾어 넣는다.
	// 빈 게임 월드에 캐릭터를 세우고 조준 피치를 훑으며 제자리와 여덟 방향 이동을 재생해, 본 로컬 트랜스폼을 모은다.
	TArray<TArray<FTransform>> SampleGameplayPoses(UCharacterDataAsset* Data, const USkeletalMesh* Mesh)
	{
		TArray<TArray<FTransform>> Poses;
		UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
		GameInstance->InitializeStandalone();
		UWorld* World = GameInstance->GetWorld();
		const FURL URL(
			nullptr, TEXT("/Engine/Maps/Entry?game=/Script/Latency_MultiCombat.CombatGameMode"), TRAVEL_Absolute);
		World->SetGameMode(URL);
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();

		AActor* Floor = World->SpawnActor<AActor>();
		UBoxComponent* FloorCollision = NewObject<UBoxComponent>(Floor);
		Floor->SetRootComponent(FloorCollision);
		FloorCollision->SetBoxExtent(FVector(10000.f, 10000.f, 50.f));
		FloorCollision->SetCollisionProfileName(TEXT("BlockAll"));
		FloorCollision->RegisterComponent();
		Floor->SetActorLocation(FVector(0.f, 0.f, -50.f));

		const FVector Start(0.f, 0.f, 100.f);
		ACombatCharacter* Pawn = World->SpawnActorDeferred<ACombatCharacter>(
			ACombatCharacter::StaticClass(), FTransform(Start), nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Pawn->CharacterData = Data;
		UGameplayStatics::FinishSpawningActor(Pawn, FTransform(Start));
		ACombatPlayerController* Controller = World->SpawnActor<ACombatPlayerController>();
		Controller->SetAsLocalPlayerController();
		Controller->Possess(Pawn);
		USkeletalMeshComponent* Body = Pawn->GetMesh();
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

		if (Body->GetSkeletalMeshAsset() == Mesh)
		{
			const FVector2D Moves[] = {
				{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}, {-1.0, 1.0}, {-1.0, 0.0}, {-1.0, -1.0}, {0.0, -1.0}, {1.0, -1.0}};
			for (float Pitch = -80.f; Pitch <= 80.f; Pitch += 20.f)
			{
				for (const FVector2D& Move : Moves)
				{
					Pawn->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
					Pawn->GetCharacterMovement()->StopMovementImmediately();
					Controller->SetControlRotation(FRotator(Pitch, 0.f, 0.f));
					const FVector Direction = FVector(Move, 0.0).GetSafeNormal();
					// 60 FPS로 1.5초. 앞 0.5초는 조준 피치와 이동 속도가 자리 잡는 시간이라 버린다.
					for (int32 Frame = 0; Frame < 90; ++Frame)
					{
						if (!Direction.IsZero())
						{
							Pawn->AddMovementInput(Direction, 1.f, true);
						}
						++GFrameCounter;
						World->Tick(LEVELTICK_All, 1.f / 60.f);
						if (Frame >= 30 && Frame % 2 == 0)
						{
							Poses.Add(Body->GetBoneSpaceTransforms());
						}
					}
				}
			}
		}
		else
		{
			UE_LOG(LogCombatAemeath, Error, TEXT("캐릭터 데이터의 메시가 %s가 아닙니다."), *Mesh->GetName());
		}

		World->EndPlay(EEndPlayReason::Quit);
		GameInstance->Shutdown();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		UE_LOG(LogCombatAemeath, Display, TEXT("게임 자세 %d개를 모았습니다."), Poses.Num());
		return Poses;
	}

	// Parent 본 공간에서 본 Child 본. 사이에 바디 없는 본(쇄골 등)이 있어도 이어서 곱한다.
	FTransform ChainTransform(const TArray<FTransform>& Pose, const FReferenceSkeleton& Skeleton, int32 Child, int32 Parent)
	{
		FTransform Result = FTransform::Identity;
		for (int32 Bone = Child; Bone != Parent && Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			Result = Result * Pose[Bone];
		}
		return Result;
	}

	// 관절 프레임 기준 회전을 X축 비틀림과 스윙으로 나눈다. 스윙은 회전축×각도 벡터의 Y·Z 성분(라디안)이다.
	// 엔진 관절에서 Swing1은 Z축, Swing2는 Y축, Twist는 X축 회전이다.
	struct FJointAngles
	{
		double Y = 0.0;
		double Z = 0.0;
		double Twist = 0.0;
	};

	FJointAngles DecomposeJoint(const FQuat& Rotation)
	{
		FQuat Swing, Twist;
		Rotation.GetNormalized().ToSwingTwist(FVector::XAxisVector, Swing, Twist);
		if (Swing.W < 0.0)
		{
			Swing = Swing * -1.0;
		}
		FVector Axis;
		double Angle;
		Swing.ToAxisAndAngle(Axis, Angle);
		return {Axis.Y * Angle, Axis.Z * Angle, FMath::UnwindRadians(Twist.GetTwistAngle(FVector::XAxisVector))};
	}

	struct FJointFit
	{
		FQuat ChildFrame = FQuat::Identity; // 자식 바디 공간의 관절 프레임
		FQuat Neutral = FQuat::Identity;    // 한계 원뿔의 중심 자세. 부모 바디 공간에서 본 자식 바디 회전
		double Swing1 = 0.0;
		double Swing2 = 0.0;
		double Twist = 0.0;
	};

	// 샘플 자세가 모두 들어가는 가장 작은 타원 원뿔을 찾는다. 중심은 샘플 범위의 가운데, 장축은 Z(Swing1)로 돌린다.
	// 바인드 포즈만 기준으로 대칭 한계를 두면 총을 든 자세가 한계 밖이라, 래그돌 첫 프레임에 관절이 튄다.
	FJointFit FitJoint(const TArray<FQuat>& Rotations, const FVector& Along, const FRagdollBone& Minimum)
	{
		FJointFit Fit;
		const FQuat Base = FRotationMatrix::MakeFromX(Along).ToQuat();
		Fit.Neutral = Rotations[0];
		TArray<FJointAngles> Samples;
		const auto Measure = [&](const FQuat& Frame)
		{
			Samples.Reset();
			for (const FQuat& Rotation : Rotations)
			{
				Samples.Add(DecomposeJoint(Frame.Inverse() * Fit.Neutral.Inverse() * Rotation * Frame));
			}
		};
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			Measure(Base);
			FJointAngles Low{UE_BIG_NUMBER, UE_BIG_NUMBER, UE_BIG_NUMBER};
			FJointAngles High{-UE_BIG_NUMBER, -UE_BIG_NUMBER, -UE_BIG_NUMBER};
			for (const FJointAngles& Sample : Samples)
			{
				Low = {FMath::Min(Low.Y, Sample.Y), FMath::Min(Low.Z, Sample.Z), FMath::Min(Low.Twist, Sample.Twist)};
				High = {FMath::Max(High.Y, Sample.Y), FMath::Max(High.Z, Sample.Z), FMath::Max(High.Twist, Sample.Twist)};
			}
			const FVector Swing(0.0, (Low.Y + High.Y) * 0.5, (Low.Z + High.Z) * 0.5);
			const FQuat Center = (Swing.IsNearlyZero() ? FQuat::Identity : FQuat(Swing.GetSafeNormal(), Swing.Size())) *
				FQuat(FVector::XAxisVector, (Low.Twist + High.Twist) * 0.5);
			Fit.Neutral = (Fit.Neutral * Base * Center * Base.Inverse()).GetNormalized();
		}

		double BestArea = UE_BIG_NUMBER;
		constexpr double Floor = 1e-3;
		for (int32 Step = 0; Step < 36; ++Step)
		{
			const FQuat Frame = Base * FQuat(FVector::XAxisVector, UE_DOUBLE_PI * Step / 36.0);
			Measure(Frame);
			double Z = Floor, Y = Floor, Twist = 0.0;
			for (const FJointAngles& Sample : Samples)
			{
				Z = FMath::Max(Z, FMath::Abs(Sample.Z));
				Y = FMath::Max(Y, FMath::Abs(Sample.Y));
				Twist = FMath::Max(Twist, FMath::Abs(Sample.Twist));
			}
			double Scale = 1.0;
			for (const FJointAngles& Sample : Samples)
			{
				Scale = FMath::Max(Scale, FMath::Sqrt(FMath::Square(Sample.Z / Z) + FMath::Square(Sample.Y / Y)));
			}
			Z *= Scale;
			Y *= Scale;
			if (Z >= Y && Z * Y < BestArea)
			{
				BestArea = Z * Y;
				Fit.ChildFrame = Frame;
				Fit.Swing1 = FMath::RadiansToDegrees(Z);
				Fit.Swing2 = FMath::RadiansToDegrees(Y);
				Fit.Twist = FMath::RadiansToDegrees(Twist);
			}
		}
		Fit.Swing1 = FMath::Min(FMath::Max(Fit.Swing1 + JointMarginDegrees, double(Minimum.Swing)), MaxJointLimitDegrees);
		Fit.Swing2 = FMath::Min(FMath::Max(Fit.Swing2 + JointMarginDegrees, double(Minimum.MinorSwing)), MaxJointLimitDegrees);
		Fit.Twist = FMath::Min(FMath::Max(Fit.Twist + JointMarginDegrees, double(Minimum.Twist)), MaxJointLimitDegrees);
		return Fit;
	}

	// 관절의 비틀림 축: 다음 본 방향, 없으면 Biped 자식 본들의 평균 방향(본 공간).
	FVector BoneAxis(const FReferenceSkeleton& Skeleton, int32 Bone, const TCHAR* Along)
	{
		const TArray<FTransform>& Ref = Skeleton.GetRefBonePose();
		if (Along)
		{
			const int32 Next = Skeleton.FindBoneIndex(Along);
			if (Next != INDEX_NONE)
			{
				const FVector Direction = ChainTransform(Ref, Skeleton, Next, Bone).GetLocation().GetSafeNormal();
				if (!Direction.IsNearlyZero())
				{
					return Direction;
				}
			}
		}
		FVector Sum = FVector::ZeroVector;
		for (int32 Child = Bone + 1; Child < Skeleton.GetRawBoneNum(); ++Child)
		{
			if (Skeleton.GetParentIndex(Child) == Bone && Skeleton.GetBoneName(Child).ToString().StartsWith(TEXT("Bip001")))
			{
				Sum += Ref[Child].GetLocation().GetSafeNormal();
			}
		}
		return Sum.IsNearlyZero() ? FVector::XAxisVector : Sum.GetSafeNormal();
	}

	bool IsUnder(const FReferenceSkeleton& Skeleton, int32 Bone, int32 Ancestor)
	{
		for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			if (Bone == Ancestor)
			{
				return true;
			}
		}
		return false;
	}

	// 발 바디는 바닥면이 발바닥과 같은 상자로 만든다. 본 축에 맞춘 캡슐은 끝이 둥글어 서 있을 때부터 바닥 아래로 나와,
	// 래그돌이 시작되면 바닥이 발을 밀어 올리며 다리가 튄다.
	void FitFootBox(UBodySetup* Body, const USkeletalMesh* Mesh, int32 Foot, const TArray<FBoneVertInfo>& Infos)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		const FTransform FootInMesh = ReferenceComponentSpace(Mesh, Skeleton.GetBoneName(Foot));
		TArray<FVector> Points;
		for (int32 Bone = Foot; Bone < Skeleton.GetRawBoneNum(); ++Bone)
		{
			if (IsUnder(Skeleton, Bone, Foot) && Skeleton.GetBoneName(Bone).ToString().StartsWith(TEXT("Bip001")))
			{
				const FTransform BoneInMesh = ReferenceComponentSpace(Mesh, Skeleton.GetBoneName(Bone));
				for (const FVector3f& Position : Infos[Bone].Positions)
				{
					Points.Add(BoneInMesh.TransformPosition(FVector(Position)));
				}
			}
		}
		if (Points.IsEmpty())
		{
			UE_LOG(LogCombatAemeath, Warning, TEXT("%s에 정점이 없어 캡슐을 그대로 둡니다."), *Skeleton.GetBoneName(Foot).ToString());
			return;
		}
		FVector Forward = FVector::ZeroVector;
		for (const FVector& Point : Points)
		{
			Forward += Point - FootInMesh.GetLocation();
		}
		Forward.Z = 0.0;
		Forward = Forward.IsNearlyZero() ? FVector::YAxisVector : Forward.GetSafeNormal();
		const FQuat Ground = FRotationMatrix::MakeFromXZ(Forward, FVector::ZAxisVector).ToQuat();
		FBox Bounds(ForceInit);
		for (const FVector& Point : Points)
		{
			Bounds += Ground.UnrotateVector(Point);
		}
		const FTransform BoxInFoot =
			FTransform(Ground, Ground.RotateVector(Bounds.GetCenter())).GetRelativeTransform(FootInMesh);
		const FVector Size = Bounds.GetSize();
		FKBoxElem Box(Size.X, Size.Y, Size.Z);
		Box.Center = BoxInFoot.GetLocation();
		Box.Rotation = BoxInFoot.Rotator();
		Body->AggGeom.EmptyElements();
		Body->AggGeom.BoxElems.Add(Box);
	}

	// 처음 자세에서 겹치는 바디끼리는 충돌을 끈다. 엔진의 자동 생성과 같은 처리다.
	void DisableOverlappingCollision(UPhysicsAsset* Asset, USkeletalMesh* Mesh)
	{
		FPreviewScene Scene;
		ASkeletalMeshActor* Actor = Scene.GetWorld()->SpawnActor<ASkeletalMeshActor>();
		USkeletalMeshComponent* Component = Actor->GetSkeletalMeshComponent();
		Component->SetSkeletalMesh(Mesh);
		Component->SetPhysicsAsset(Asset);
		Actor->RegisterAllComponents();
		const TArray<FBodyInstance*>& Bodies = Component->Bodies;
		for (int32 Index = 0; Index < Bodies.Num(); ++Index)
		{
			if (!Bodies[Index] || !Bodies[Index]->BodySetup.IsValid())
			{
				continue;
			}
			const FTransform Transform = Bodies[Index]->GetUnrealWorldTransform();
			for (int32 Other = Index + 1; Other < Bodies.Num(); ++Other)
			{
				if (Bodies[Other] && Bodies[Other]->BodySetup.IsValid() &&
					Bodies[Index]->OverlapTestForBody(Transform.GetLocation(), Transform.GetRotation(), Bodies[Other]))
				{
					Asset->DisableCollision(Index, Other);
				}
			}
		}
		UE_CLOG(Bodies.IsEmpty(), LogCombatAemeath, Warning, TEXT("미리보기 바디가 없어 겹침 검사를 건너뜁니다."));
	}

	// 바디 모양은 그 본과 바디 없는 Biped 자식 본(트위스트, 손가락, 발가락, 쇄골)의 정점으로 잡는다.
	// Biped가 아닌 본(머리카락, 치마, 장식, 무기 위치)은 바디도 만들지 않고 부모 바디 모양에도 섞지 않는다.
	// 섞으면 긴 머리카락이 머리 캡슐을, 치마가 골반 캡슐을 부풀린다.
	bool BuildPhysicsBodies(UPhysicsAsset* Asset, USkeletalMesh* Mesh, const TArray<TArray<FTransform>>& Poses)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		TArray<int32> BodyBones;
		TMap<int32, const FRagdollBone*> RagdollBoneOf;
		for (const FRagdollBone& Entry : RagdollBones)
		{
			const int32 Bone = Skeleton.FindBoneIndex(Entry.Bone);
			if (Bone == INDEX_NONE)
			{
				UE_LOG(LogCombatAemeath, Error, TEXT("피직스 바디 본 %s가 없습니다."), Entry.Bone);
				return false;
			}
			BodyBones.Add(Bone);
			RagdollBoneOf.Add(Bone, &Entry);
		}
		BodyBones.Sort(); // 레퍼런스 스켈레톤은 부모가 자식보다 앞이라, 부모 바디가 먼저 생긴다.
		TArray<int32> KeepOut = BodyBones;
		for (int32 Bone = 0; Bone < Skeleton.GetRawBoneNum(); ++Bone)
		{
			if (!Skeleton.GetBoneName(Bone).ToString().StartsWith(TEXT("Bip001")))
			{
				KeepOut.Add(Bone);
			}
		}

		TArray<FBoneVertInfo> Infos;
		FMeshUtilitiesEngine::CalcBoneVertInfos(Mesh, Infos, true, 0);
		FPhysAssetCreateParams Params;
		Params.GeomType = EFG_Sphyl;
		Params.VertWeight = EVW_DominantWeight;
		Params.bIncludeChildBones = true;
		Params.bAutoOrientToBone = true;
		Params.bAlwaysUseVertices = true;

		Asset->SetPreviewMesh(Mesh, false);
		for (const int32 Bone : BodyBones)
		{
			const FName BoneName = Skeleton.GetBoneName(Bone);
			const int32 Body = FPhysicsAssetUtils::CreateNewBody(Asset, BoneName, Params);
			if (!FPhysicsAssetUtils::CreateCollisionFromBone(
					Asset->SkeletalBodySetups[Body], Mesh, Bone, Params, Infos[Bone], Asset, KeepOut))
			{
				UE_LOG(LogCombatAemeath, Error, TEXT("%s 바디 모양을 만들지 못했습니다."), *BoneName.ToString());
				return false;
			}
			if (BoneName == LeftFootBone || BoneName == RightFootBone)
			{
				FitFootBox(Asset->SkeletalBodySetups[Body], Mesh, Bone, Infos);
			}
			int32 Parent = Skeleton.GetParentIndex(Bone);
			while (Parent != INDEX_NONE && !BodyBones.Contains(Parent))
			{
				Parent = Skeleton.GetParentIndex(Parent);
			}
			if (Parent == INDEX_NONE)
			{
				continue;
			}
			const FName ParentName = Skeleton.GetBoneName(Parent);
			const int32 Constraint = FPhysicsAssetUtils::CreateNewConstraint(Asset, BoneName);
			UPhysicsConstraintTemplate* Template = Asset->ConstraintSetup[Constraint];
			FConstraintInstance& Joint = Template->DefaultInstance;
			Joint.ConstraintBone1 = BoneName;
			Joint.ConstraintBone2 = ParentName;
			TArray<FQuat> Rotations;
			for (const TArray<FTransform>& Pose : Poses)
			{
				Rotations.Add(ChainTransform(Pose, Skeleton, Bone, Parent).GetRotation().GetNormalized());
			}
			const FRagdollBone& Entry = *RagdollBoneOf[Bone];
			const FJointFit Fit = FitJoint(Rotations, BoneAxis(Skeleton, Bone, Entry.Along), Entry);
			// 관절은 자식 본 원점에 둔다. 두 프레임은 Neutral 자세에서 겹친다.
			Joint.SetRefFrame(EConstraintFrame::Frame1, FTransform(Fit.ChildFrame, FVector::ZeroVector));
			Joint.SetRefFrame(EConstraintFrame::Frame2, FTransform(Fit.Neutral * Fit.ChildFrame,
				ChainTransform(Skeleton.GetRefBonePose(), Skeleton, Bone, Parent).GetLocation()));
			Joint.SetAngularSwing1Limit(ACM_Limited, static_cast<float>(Fit.Swing1));
			Joint.SetAngularSwing2Limit(ACM_Limited, static_cast<float>(Fit.Swing2));
			Joint.SetAngularTwistLimit(ACM_Limited, static_cast<float>(Fit.Twist));
			Template->SetDefaultProfile(Joint);
			UE_LOG(LogCombatAemeath, Display, TEXT("관절 %s: 스윙 %.0f/%.0f도, 비틀림 %.0f도 (자세 %d개)"),
				*BoneName.ToString(), Fit.Swing1, Fit.Swing2, Fit.Twist, Rotations.Num());
			Asset->DisableCollision(Body, Asset->FindBodyIndex(ParentName));
		}
		Asset->UpdateBodySetupIndexMap();
		Asset->UpdateBoundsBodiesArray();
		DisableOverlappingCollision(Asset, Mesh);
		UE_LOG(LogCombatAemeath, Display, TEXT("피직스 바디 %d개, 관절 %d개"), Asset->SkeletalBodySetups.Num(),
			Asset->ConstraintSetup.Num());
		return true;
	}

	// 사망 래그돌용 피직스 에셋을 만들어 메시에 지정한다. 메시에 이미 피직스 에셋이 있으면 그대로 둔다.
	// bRebuild(-RebuildRagdoll)이면 이 커맨드릿이 만든 PA_Aemeath를 같은 자리에서 다시 만든다.
	// 에디터에서 손본 값도 사라지므로 명시적으로 요청할 때만 한다.
	bool CreatePhysicsAsset(USkeletalMesh* Mesh, const UBlendSpace* Locomotion, UCharacterDataAsset* Data, bool bRebuild)
	{
		const FString Name = TEXT("PA_Aemeath");
		UPhysicsAsset* Asset = LoadExisting<UPhysicsAsset>(OutputFolder, Name);
		UPhysicsAsset* Current = Mesh->GetPhysicsAsset();
		if (Current && !(bRebuild && Current == Asset))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("%s에 피직스 에셋 %s가 이미 있어 그대로 둡니다."), *Mesh->GetName(),
				*Current->GetName());
			return true;
		}
		const bool bBuild = !Asset || bRebuild;
		// 관절 한계를 맞출 자세. 게임 자세는 지금 피직스 에셋을 쓰는 캐릭터로 모으므로 바디를 지우기 전에 모은다.
		TArray<TArray<FTransform>> Poses;
		if (bBuild)
		{
			Poses = SampleRagdollPoses(Mesh, Locomotion);
			Poses.Append(SampleGameplayPoses(Data, Mesh));
		}
		if (!Asset)
		{
			UPackage* Package = CreatePackage(*(OutputFolder / Name));
			Asset = NewObject<UPhysicsAsset>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
			FAssetRegistryModule::AssetCreated(Asset);
		}
		else if (bRebuild)
		{
			Asset->Modify();
			while (!Asset->ConstraintSetup.IsEmpty())
			{
				FPhysicsAssetUtils::DestroyConstraint(Asset, Asset->ConstraintSetup.Num() - 1);
			}
			while (!Asset->SkeletalBodySetups.IsEmpty())
			{
				FPhysicsAssetUtils::DestroyBody(Asset, Asset->SkeletalBodySetups.Num() - 1);
			}
			Asset->CollisionDisableTable.Empty();
			UE_LOG(LogCombatAemeath, Display, TEXT("%s를 다시 만듭니다."), *Name);
		}
		if (bBuild && (!BuildPhysicsBodies(Asset, Mesh, Poses) || !SaveAsset(Asset)))
		{
			return false;
		}
		if (Current == Asset)
		{
			return true;
		}
		Mesh->Modify();
		Mesh->SetPhysicsAsset(Asset);
		return SaveAsset(Mesh);
	}
}

UCombatAemeathSetupCommandlet::UCombatAemeathSetupCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UCombatAemeathSetupCommandlet::Main(const FString& Params)
{
	using namespace CombatAemeathSetup;
	USkeletalMesh* Mesh = LoadExisting<USkeletalMesh>(SourceFolder, TEXT("Aemeath"));
	USkeleton* Skeleton = Mesh ? Mesh->GetSkeleton() : nullptr;
	UAnimSequence* Idle = LoadAnimation(TEXT("A_Aemeath_RifleIdle"));
	const UCharacterDataAsset* Mannequin = LoadExisting<UCharacterDataAsset>(DataFolder, TEXT("DA_DefaultCharacter"));
	if (!Skeleton || !Idle || !Mannequin)
	{
		UE_LOG(LogCombatAemeath, Error, TEXT("에이메스 메시·스켈레톤·Idle 또는 DA_DefaultCharacter를 찾지 못했습니다."));
		return 1;
	}

	FGripResult Grip;
	if (!ComputeGrip(Idle, Mannequin, Grip))
	{
		return 1;
	}
	AddGripSocket(Skeleton, Grip);

	FLocomotionSpeeds Speeds;
	TArray<FCombatDirectionalSpeed> RunSpeeds;
	UBlendSpace* BlendSpace = MeasureRunSpeeds(RunSpeeds) ? CreateBlendSpace(Skeleton, Idle, Speeds) : nullptr;
	UClass* AnimClass = BlendSpace ? CreateAnimBlueprint(Skeleton, Mesh, BlendSpace, Grip, Speeds.Run, RunSpeeds) : nullptr;
	UCharacterDataAsset* Data = AnimClass ? CreateCharacterData(Mannequin, Mesh, AnimClass) : nullptr;
	if (!Data || !FitBodyToCapsule(Data, Mesh) ||
		!CreatePhysicsAsset(Mesh, BlendSpace, Data, FParse::Param(*Params, TEXT("RebuildRagdoll"))))
	{
		return 1;
	}
	UE_LOG(LogCombatAemeath, Display, TEXT("에이메스 캐릭터 설정 완료"));
	return 0;
}
