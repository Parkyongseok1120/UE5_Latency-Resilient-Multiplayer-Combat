#include "Animation/CombatAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CombatCharacter.h"
#include "CombatWeapon.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/UWeaponDataAsset.h"
#include "Engine/SkeletalMeshSocket.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

static bool ResolveLeftHandGrip(const ACombatCharacter* Character, FName RightHandBone, FTransform& OutGrip)
{
	const ACombatWeapon* Weapon = Character ? Character->GetWeapon() : nullptr;
	const UWeaponDataAsset* Data = IsValid(Weapon) ? Weapon->WeaponData.Get() : nullptr;
	if (!Data || Data->LeftHandGripSocketName.IsNone())
	{
		return false;
	}
	const USceneComponent* Visual = Weapon->ThirdPersonMesh->GetSkeletalMeshAsset()
		? static_cast<const USceneComponent*>(Weapon->ThirdPersonMesh.Get())
		: static_cast<const USceneComponent*>(Weapon->ThirdPersonStaticMesh.Get());
	const USkeletalMeshComponent* Body = Character->GetMesh();
	if (Visual->GetAttachParent() != Body || !Visual->DoesSocketExist(Data->LeftHandGripSocketName))
	{
		return false;
	}
	FTransform AttachmentInHand = FTransform::Identity;
	if (Visual->GetAttachSocketName() != RightHandBone)
	{
		const USkeletalMeshSocket* Socket = Body->GetSocketByName(Visual->GetAttachSocketName());
		if (!Socket || Socket->BoneName != RightHandBone)
		{
			return false;
		}
		AttachmentInHand = Socket->GetSocketLocalTransform();
	}
	// Only socket-local transforms are sampled here. Evaluation uses this frame's animated right hand,
	// so support-hand IK does not chase the previous frame's weapon world transform.
	OutGrip = Data->LeftHandGripOffset * Visual->GetSocketTransform(Data->LeftHandGripSocketName, RTS_Component) *
		Visual->GetRelativeTransform() * AttachmentInHand;
	return !OutGrip.ContainsNaN();
}

// Ground speed the run samples cover when heading Direction: the two table entries on either side of it,
// interpolated around the circle, or the single reference speed without a table.
static float RunSampleGroundSpeed(const UCombatAnimInstance& Instance, float Direction)
{
	const FCombatDirectionalSpeed* Before = nullptr;
	const FCombatDirectionalSpeed* After = nullptr;
	float BeforeGap = TNumericLimits<float>::Max();
	float AfterGap = TNumericLimits<float>::Max();
	for (const FCombatDirectionalSpeed& Entry : Instance.RunSampleGroundSpeeds)
	{
		if (!FMath::IsFinite(Entry.Direction) || !FMath::IsFinite(Entry.Speed) || Entry.Speed <= 1.f)
		{
			continue;
		}
		const float Delta = FMath::FindDeltaAngleDegrees(Direction, Entry.Direction);
		if (Delta <= 0.f && -Delta < BeforeGap)
		{
			BeforeGap = -Delta;
			Before = &Entry;
		}
		if (Delta >= 0.f && Delta < AfterGap)
		{
			AfterGap = Delta;
			After = &Entry;
		}
	}
	if (!Before || !After)
	{
		return Before ? Before->Speed : After ? After->Speed : Instance.LocomotionReferenceSpeed;
	}
	const float Span = BeforeGap + AfterGap;
	return Span > UE_KINDA_SMALL_NUMBER ? FMath::Lerp(Before->Speed, After->Speed, BeforeGap / Span) : Before->Speed;
}

static FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, FName Name)
{
	const int32 Index = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
	return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
							   : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
}

struct FCombatAnimInstanceProxy : public FAnimInstanceProxy
{
	explicit FCombatAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InInstance, DeltaSeconds);
		UCombatAnimInstance* Instance = CastChecked<UCombatAnimInstance>(InInstance);
		const ACombatCharacter* Character = Cast<ACombatCharacter>(Instance->TryGetPawnOwner());
		const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
		const bool bAlive =
			Character && IsValid(Character->GetWeapon()) && Character->GetCombatState() != ECombatState::Dead;
		// The owner reads current input directly; simulated proxies use replicated RemoteViewPitch
		// through GetBaseAimRotation. Camera-manager caches can lag control input by one frame.
		const FRotator Aim = Character
			? (Character->GetController() ? Character->GetControlRotation() : Character->GetBaseAimRotation())
			: FRotator::ZeroRotator;
		float TargetPitch = bAlive && Instance->bEnableAimIK ? FRotator::NormalizeAxis(Aim.Pitch) : 0.f;
		TargetPitch = FMath::IsFinite(TargetPitch) ? TargetPitch : 0.f;
		const float Limit = FMath::Clamp(Instance->MaxAimPitch, 0.f, 89.f);
		SmoothedPitch = FMath::FInterpTo(SmoothedPitch, FMath::Clamp(TargetPitch, -Limit, Limit), DeltaSeconds,
			FMath::Max(0.f, Instance->AimInterpolationSpeed));
		AimBones = Instance->AimBones;
		RightHandBone = Instance->RightHandBone;
		LeftHandBone = Instance->LeftHandBone;
		MaxStretch = FMath::IsFinite(Instance->LeftArmMaxStretch) ? FMath::Clamp(Instance->LeftArmMaxStretch, 1.f, 1.25f) : 1.f;
		AimCorrection = FQuat::Identity;
		if (Character && Mesh)
		{
			const FQuat CharacterToMesh = Mesh->GetComponentQuat().Inverse() * Character->GetActorQuat();
			const FQuat Reference = bAlive && Instance->bEnableAimIK && !Instance->ReferenceAimRotation.ContainsNaN()
				? Instance->ReferenceAimRotation.Quaternion() : FQuat::Identity;
			// Calibrate the authored neutral barrel before adding view pitch. Applying a camera pitch of
			// zero to the uncorrected rifle pose still points its muzzle up and to the character's right.
			AimCorrection = (CharacterToMesh * FRotator(SmoothedPitch, 0.f, 0.f).Quaternion() * Reference.Inverse() *
				CharacterToMesh.Inverse()).GetNormalized();
			ElbowHint = Mesh->GetComponentTransform().InverseTransformVectorNoScale(
				Character->GetActorTransform().TransformVectorNoScale(Instance->LeftElbowHintOffset));
		}
		const bool bHasGrip =
			bAlive && Instance->bEnableLeftHandIK && ResolveLeftHandGrip(Character, RightHandBone, GripInRightHand);
		const float TargetAlpha = bHasGrip && Character->GetCombatState() != ECombatState::Reloading ? 1.f : 0.f;
		IKAlpha = bHasGrip
			? FMath::FInterpTo(IKAlpha, TargetAlpha, DeltaSeconds, FMath::Max(0.f, Instance->IKInterpolationSpeed))
			: 0.f;
		Instance->AimPitch = SmoothedPitch;
		StrideScale = 1.f;
		if (Character)
		{
			const FVector Velocity = Character->GetVelocity();
			const FVector Local = Character->GetActorRotation().UnrotateVector(FVector(Velocity.X, Velocity.Y, 0.f));
			// Velocity steps at every key press, and simulated proxies only see it at network rate. Easing the
			// blend input stops the cycle from jumping between samples and play rates.
			const float BlendInterp = FMath::IsFinite(Instance->LocomotionInterpolationSpeed)
				? FMath::Max(0.f, Instance->LocomotionInterpolationSpeed) : 0.f;
			SmoothedVelocity = BlendInterp > 0.f ? FMath::VInterpTo(SmoothedVelocity, Local, DeltaSeconds, BlendInterp) : Local;
			SmoothedVelocity = SmoothedVelocity.ContainsNaN() ? FVector::ZeroVector : SmoothedVelocity;
			// In the mesh's own units, so locomotion samples authored on the unscaled skeleton still match
			// the feet when the character data scales the body.
			const double MeshScale = Mesh ? Mesh->GetComponentScale().X : 1.0;
			const float Speed =
				static_cast<float>(SmoothedVelocity.Size2D() / FMath::Max(MeshScale, UE_KINDA_SMALL_NUMBER));
			Instance->LocomotionSpeed = FMath::IsFinite(Speed) ? Speed : 0.f;
			// Keep the last heading while stopping so the blend does not snap through the forward samples.
			if (Instance->LocomotionSpeed > 1.f)
			{
				Instance->MoveDirection = FMath::RadiansToDegrees(FMath::Atan2(SmoothedVelocity.Y, SmoothedVelocity.X));
			}
			// Past the run samples' own ground speed in this direction, longer strides and a faster cycle share
			// the speed-up evenly so neither the legs nor the feet look sped up. The stride is capped; the cycle
			// covers whatever remains.
			const float Reference = RunSampleGroundSpeed(*Instance, Instance->MoveDirection);
			const float Ratio =
				FMath::IsFinite(Reference) && Reference > 1.f ? FMath::Max(1.f, Instance->LocomotionSpeed / Reference) : 1.f;
			const float MaxStride =
				FMath::IsFinite(Instance->MaxStrideScale) ? FMath::Clamp(Instance->MaxStrideScale, 1.f, 2.f) : 1.f;
			const float Stride = FMath::Min(FMath::Sqrt(Ratio), MaxStride);
			Instance->LocomotionPlayRate = Ratio / Stride;
			// The cycle keeps its rate in the air, but the feet are only stretched while they can reach the ground.
			const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
			const float TargetStrideAlpha = bAlive && Movement && Movement->IsMovingOnGround() ? 1.f : 0.f;
			StrideAlpha = BlendInterp > 0.f
				? FMath::FInterpTo(StrideAlpha, TargetStrideAlpha, DeltaSeconds, BlendInterp) : TargetStrideAlpha;
			StrideScale = 1.f + (Stride - 1.f) * StrideAlpha;
			if (Mesh && StrideScale > 1.f + UE_KINDA_SMALL_NUMBER)
			{
				const FTransform& Component = Mesh->GetComponentTransform();
				const FVector WorldMove = Character->GetActorRotation().RotateVector(SmoothedVelocity);
				StrideDirection = Component.InverseTransformVectorNoScale(WorldMove).GetSafeNormal2D();
				StrideForward = Component.InverseTransformVectorNoScale(Character->GetActorForwardVector()).GetSafeNormal2D();
				StrideScale = StrideDirection.IsNearlyZero() ? 1.f : StrideScale;
			}
		}
		Instance->StrideScale = StrideScale;
		PelvisBone = Instance->PelvisBone;
		FootBones[0] = Instance->LeftFootBone;
		FootBones[1] = Instance->RightFootBone;
		MaxPelvisDrop =
			FMath::IsFinite(Instance->MaxStridePelvisDrop) ? FMath::Max(0.f, Instance->MaxStridePelvisDrop) : 0.f;
		Instance->LeftHandIKAlpha = IKAlpha;
		Instance->LeftHandTargetInRightHandSpace = bHasGrip ? GripInRightHand : FTransform::Identity;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		// Preserve the complete AnimBP graph, including its montage slot and foot IK.
		EvaluateAnimationNode(Output);
		const bool bWarpStride = StrideScale > 1.f + UE_KINDA_SMALL_NUMBER;
		if (AimCorrection.IsIdentity() && IKAlpha < ZERO_ANIMWEIGHT_THRESH && !bWarpStride)
		{
			return true;
		}
		FCSPose<FCompactPose> Pose;
		Pose.InitPose(Output.Pose);
		const FBoneContainer& Bones = Pose.GetPose().GetBoneContainer();
		// Legs first: the pelvis drop moves the spine, and aim correction and the support hand build on it.
		if (bWarpStride)
		{
			WarpStride(Pose);
		}
		TArray<TPair<FCompactPoseBoneIndex, float>, TInlineAllocator<12>> Rotations;
		for (const FCombatAimBone& Bone : AimBones)
		{
			const FCompactPoseBoneIndex Index = FindBone(Bones, Bone.Bone);
			if (Index.IsValid() && FMath::IsFinite(Bone.Weight))
			{
				Rotations.Emplace(Index, FMath::Clamp(Bone.Weight, 0.f, 1.f));
			}
		}
		Rotations.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
		for (const auto& Bone : Rotations)
		{
			FTransform Transform = Pose.GetComponentSpaceTransform(Bone.Key);
			Transform.SetRotation((FQuat::Slerp(FQuat::Identity, AimCorrection, Bone.Value) * Transform.GetRotation())
				.GetNormalized());
			const FBoneTransform Change(Bone.Key, Transform);
			Pose.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}

		const FCompactPoseBoneIndex RightHand = FindBone(Bones, RightHandBone);
		const FCompactPoseBoneIndex Hand = FindBone(Bones, LeftHandBone);
		const FCompactPoseBoneIndex Elbow =
			Hand.IsValid() ? Bones.GetParentBoneIndex(Hand) : FCompactPoseBoneIndex(INDEX_NONE);
		const FCompactPoseBoneIndex Shoulder =
			Elbow.IsValid() ? Bones.GetParentBoneIndex(Elbow) : FCompactPoseBoneIndex(INDEX_NONE);
		if (IKAlpha > ZERO_ANIMWEIGHT_THRESH && RightHand.IsValid() && Shoulder.IsValid())
		{
			const FTransform Target = GripInRightHand * Pose.GetComponentSpaceTransform(RightHand);
			FTransform Upper = Pose.GetComponentSpaceTransform(Shoulder);
			FTransform Lower = Pose.GetComponentSpaceTransform(Elbow);
			FTransform End = Pose.GetComponentSpaceTransform(Hand);
			const FVector Pole = Upper.GetLocation() + AimCorrection.RotateVector(ElbowHint);
			AnimationCore::SolveTwoBoneIK(
				Upper, Lower, End, Pole, Target.GetLocation(), MaxStretch > 1.f, 1.0, MaxStretch);
			End.SetRotation(Target.GetRotation());
			const FBoneTransform Changes[] = {
				FBoneTransform(Shoulder, Upper), FBoneTransform(Elbow, Lower), FBoneTransform(Hand, End)};
			Pose.LocalBlendCSBoneTransforms(MakeArrayView(Changes), IKAlpha);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
		return true;
	}

	// Stretches each foot along the movement away from its hip by StrideScale, so the planted foot keeps pace
	// with the ground at a slower cycle. Lowers the pelvis when a foot would be out of reach, then bends the legs
	// onto the new feet. The feet keep their authored rotation.
	void WarpStride(FCSPose<FCompactPose>& Pose) const
	{
		struct FLeg
		{
			FCompactPoseBoneIndex Thigh = FCompactPoseBoneIndex(INDEX_NONE);
			FCompactPoseBoneIndex Calf = FCompactPoseBoneIndex(INDEX_NONE);
			FCompactPoseBoneIndex Foot = FCompactPoseBoneIndex(INDEX_NONE);
			FVector Target = FVector::ZeroVector;
		};
		const FBoneContainer& Bones = Pose.GetPose().GetBoneContainer();
		const FCompactPoseBoneIndex Pelvis = FindBone(Bones, PelvisBone);
		if (!Pelvis.IsValid())
		{
			return;
		}
		FLeg Legs[2];
		double Drop = 0.0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FLeg& Leg = Legs[Side];
			Leg.Foot = FindBone(Bones, FootBones[Side]);
			Leg.Calf = Leg.Foot.IsValid() ? Bones.GetParentBoneIndex(Leg.Foot) : FCompactPoseBoneIndex(INDEX_NONE);
			Leg.Thigh = Leg.Calf.IsValid() ? Bones.GetParentBoneIndex(Leg.Calf) : FCompactPoseBoneIndex(INDEX_NONE);
			if (!Leg.Thigh.IsValid() || !Bones.BoneIsChildOf(Leg.Thigh, Pelvis))
			{
				return;
			}
			const FVector Hip = Pose.GetComponentSpaceTransform(Leg.Thigh).GetLocation();
			const FVector Knee = Pose.GetComponentSpaceTransform(Leg.Calf).GetLocation();
			const FVector Ankle = Pose.GetComponentSpaceTransform(Leg.Foot).GetLocation();
			Leg.Target = Ankle + StrideDirection * (FVector::DotProduct(Ankle - Hip, StrideDirection) * (StrideScale - 1.0));
			// Pelvis drop that brings the hip within reach of the stretched foot without straightening the knee.
			const double Reach = (FVector::Distance(Hip, Knee) + FVector::Distance(Knee, Ankle)) * 0.995;
			const FVector ToTarget = Leg.Target - Hip;
			const double Horizontal = ToTarget.SizeSquared2D();
			const double Allowed = Horizontal < Reach * Reach ? FMath::Sqrt(Reach * Reach - Horizontal) : 0.0;
			Drop = FMath::Max(Drop, -ToTarget.Z - Allowed);
		}
		Drop = FMath::Clamp(Drop, 0.0, static_cast<double>(MaxPelvisDrop));
		if (Drop > UE_KINDA_SMALL_NUMBER)
		{
			FTransform Lowered = Pose.GetComponentSpaceTransform(Pelvis);
			Lowered.AddToTranslation(FVector(0.0, 0.0, -Drop));
			const FBoneTransform Change(Pelvis, Lowered);
			Pose.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
		for (const FLeg& Leg : Legs)
		{
			FTransform Upper = Pose.GetComponentSpaceTransform(Leg.Thigh);
			FTransform Lower = Pose.GetComponentSpaceTransform(Leg.Calf);
			FTransform End = Pose.GetComponentSpaceTransform(Leg.Foot);
			// Keep the knee bending the way it was authored. A nearly straight leg has no bend of its own,
			// so a small bias toward the character's front picks the side without a jump.
			const FVector Bend = Lower.GetLocation() -
				FMath::ClosestPointOnSegment(Lower.GetLocation(), Upper.GetLocation(), End.GetLocation()) +
				StrideForward * 2.0;
			const FVector Pole = Lower.GetLocation() + Bend.GetSafeNormal() * 50.0;
			AnimationCore::SolveTwoBoneIK(Upper, Lower, End, Pole, Leg.Target, false, 1.0, 1.0);
			const FBoneTransform Changes[] = {
				FBoneTransform(Leg.Thigh, Upper), FBoneTransform(Leg.Calf, Lower), FBoneTransform(Leg.Foot, End)};
			Pose.LocalBlendCSBoneTransforms(MakeArrayView(Changes), 1.f);
		}
	}

	FVector SmoothedVelocity = FVector::ZeroVector;
	FVector StrideDirection = FVector::ForwardVector;
	FVector StrideForward = FVector::ForwardVector;
	FName PelvisBone;
	FName FootBones[2];
	float StrideAlpha = 0.f;
	float StrideScale = 1.f;
	float MaxPelvisDrop = 0.f;
	TArray<FCombatAimBone> AimBones;
	FName RightHandBone;
	FName LeftHandBone;
	FQuat AimCorrection = FQuat::Identity;
	FVector ElbowHint = FVector::ZeroVector;
	FTransform GripInRightHand = FTransform::Identity;
	float SmoothedPitch = 0.f;
	float IKAlpha = 0.f;
	float MaxStretch = 1.f;
};

UCombatAnimInstance::UCombatAnimInstance()
{
	AimBones = {{TEXT("spine_01"), 0.20f}, {TEXT("spine_02"), 0.20f}, {TEXT("spine_03"), 0.20f},
		{TEXT("spine_04"), 0.10f}, {TEXT("spine_05"), 0.10f}, {TEXT("neck_01"), 0.10f}, {TEXT("neck_02"), 0.05f},
		{TEXT("head"), 0.05f}, {TEXT("clavicle_l"), 0.20f}, {TEXT("clavicle_r"), 0.20f}};
}

FAnimInstanceProxy* UCombatAnimInstance::CreateAnimInstanceProxy()
{
	return new FCombatAnimInstanceProxy(this);
}

void UCombatAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
