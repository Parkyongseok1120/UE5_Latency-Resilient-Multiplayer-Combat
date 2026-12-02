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
#include "Components/CapsuleComponent.h"
#include "Data/UCharacterDataAsset.h"
#include "Data/UWeaponDataAsset.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "K2Node_VariableGet.h"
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

	// 제자리 이동 애니메이션의 이동 속도. 바닥에 닿은 발(더 낮은 발)이 뒤로 미끄러지는 수평 속도의 중앙값이다.
	float EstimateLocomotionSpeed(const UAnimSequence* Sequence)
	{
		const double Length = Sequence->GetPlayLength();
		constexpr int32 Steps = 60;
		TArray<float> Speeds;
		FTransform PreviousLeft, PreviousRight;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const double Time = Length * Step / Steps;
			FTransform Left, Right;
			if (!SampleComponentSpace(Sequence, LeftFootBone, Time, Left) ||
				!SampleComponentSpace(Sequence, RightFootBone, Time, Right))
			{
				return 0.f;
			}
			if (Step > 0)
			{
				const bool bLeftPlanted = Left.GetLocation().Z < Right.GetLocation().Z;
				const FVector Delta = bLeftPlanted ? Left.GetLocation() - PreviousLeft.GetLocation()
												   : Right.GetLocation() - PreviousRight.GetLocation();
				Speeds.Add(static_cast<float>(Delta.Size2D() / (Length / Steps)));
			}
			PreviousLeft = Left;
			PreviousRight = Right;
		}
		Speeds.Sort();
		return Speeds.IsEmpty() ? 0.f : Speeds[Speeds.Num() / 2];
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
		float RunSpeed)
	{
		const FString Name = TEXT("ABP_Aemeath_Rifle");
		if (UAnimBlueprint* Existing = LoadExisting<UAnimBlueprint>(OutputFolder, Name))
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("기존 AnimBP 사용: %s"), *Existing->GetPathName());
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
	const TCHAR* const PhysicsBodyBones[] = {TEXT("Bip001Pelvis"), TEXT("Bip001Spine"), TEXT("Bip001Spine1"),
		TEXT("Bip001Spine2"), TEXT("Bip001Neck"), TEXT("Bip001Head"), TEXT("Bip001LUpperArm"), TEXT("Bip001LForearm"),
		TEXT("Bip001LHand"), TEXT("Bip001RUpperArm"), TEXT("Bip001RForearm"), TEXT("Bip001RHand"), TEXT("Bip001LThigh"),
		TEXT("Bip001LCalf"), TEXT("Bip001LFoot"), TEXT("Bip001RThigh"), TEXT("Bip001RCalf"), TEXT("Bip001RFoot")};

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
	bool BuildPhysicsBodies(UPhysicsAsset* Asset, USkeletalMesh* Mesh)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		TArray<int32> BodyBones;
		for (const TCHAR* Name : PhysicsBodyBones)
		{
			const int32 Bone = Skeleton.FindBoneIndex(Name);
			if (Bone == INDEX_NONE)
			{
				UE_LOG(LogCombatAemeath, Error, TEXT("피직스 바디 본 %s가 없습니다."), Name);
				return false;
			}
			BodyBones.Add(Bone);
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
		Params.AngularConstraintMode = ACM_Limited;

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
			Template->DefaultInstance.SetAngularSwing1Motion(Params.AngularConstraintMode);
			Template->DefaultInstance.SetAngularSwing2Motion(Params.AngularConstraintMode);
			Template->DefaultInstance.SetAngularTwistMotion(Params.AngularConstraintMode);
			// 관절은 자식 본 원점에 둔다.
			Template->DefaultInstance.ConstraintBone1 = BoneName;
			Template->DefaultInstance.ConstraintBone2 = ParentName;
			Template->DefaultInstance.SnapTransformsToDefault(EConstraintTransformComponentFlags::All, Asset);
			Template->SetDefaultProfile(Template->DefaultInstance);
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
	bool CreatePhysicsAsset(USkeletalMesh* Mesh)
	{
		if (UPhysicsAsset* Current = Mesh->GetPhysicsAsset())
		{
			UE_LOG(LogCombatAemeath, Display, TEXT("%s에 피직스 에셋 %s가 이미 있어 그대로 둡니다."), *Mesh->GetName(),
				*Current->GetName());
			return true;
		}
		const FString Name = TEXT("PA_Aemeath");
		UPhysicsAsset* Asset = LoadExisting<UPhysicsAsset>(OutputFolder, Name);
		if (!Asset)
		{
			UPackage* Package = CreatePackage(*(OutputFolder / Name));
			Asset = NewObject<UPhysicsAsset>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
			if (!BuildPhysicsBodies(Asset, Mesh))
			{
				return false;
			}
			FAssetRegistryModule::AssetCreated(Asset);
			if (!SaveAsset(Asset))
			{
				return false;
			}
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
	UBlendSpace* BlendSpace = CreateBlendSpace(Skeleton, Idle, Speeds);
	UClass* AnimClass = BlendSpace ? CreateAnimBlueprint(Skeleton, Mesh, BlendSpace, Grip, Speeds.Run) : nullptr;
	UCharacterDataAsset* Data = AnimClass ? CreateCharacterData(Mannequin, Mesh, AnimClass) : nullptr;
	if (!Data || !FitBodyToCapsule(Data, Mesh) || !CreatePhysicsAsset(Mesh))
	{
		return 1;
	}
	UE_LOG(LogCombatAemeath, Display, TEXT("에이메스 캐릭터 설정 완료"));
	return 0;
}
