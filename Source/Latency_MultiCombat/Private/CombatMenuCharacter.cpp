#include "CombatMenuCharacter.h"
#include "Animation/AnimationAsset.h"
#include "Character/TrueSyncCharacterLookAsset.h"
#include "Character/TrueSyncCharacterShadingComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/CombatRules.h"
#include "Data/UCharacterDataAsset.h"
#include "Data/UWeaponDataAsset.h"
#include "Engine/SkeletalMesh.h"

ACombatMenuCharacter::ACombatMenuCharacter()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Weapon = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(Body);
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// 캐릭터 룩(셀 셰이딩·아웃라인)은 몸에만 적용한다. 전투에서도 무기는 별도 액터라 룩을 받지 않는다.
	Weapon->ComponentTags.Add(UTrueSyncCharacterShadingComponent::IgnoreComponentTag);
	Shading = CreateDefaultSubobject<UTrueSyncCharacterShadingComponent>(TEXT("Shading"));
}

void ACombatMenuCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyCharacter();
}

void ACombatMenuCharacter::ApplyCharacter()
{
	const UCharacterDataAsset* Data = CharacterData.LoadSynchronous();
	USkeletalMesh* Mesh = Data ? Data->CharacterSkelMesh.LoadSynchronous() : nullptr;
	Body->SetSkeletalMesh(Mesh);
	if (!Data || !Mesh)
	{
		Weapon->SetSkeletalMesh(nullptr);
		return;
	}
	Body->SetRelativeLocation(FCombatRules::SanitizeVector(Data->MeshLocationOffset, FVector(0.f, 0.f, -90.f)));
	Body->SetRelativeRotation(FCombatRules::SanitizeRotator(Data->MeshRotationOffset, FRotator(0.f, -90.f, 0.f)));
	const float Scale = FMath::IsFinite(Data->MeshScale) ? FMath::Clamp(Data->MeshScale, 0.5f, 2.f) : 1.f;
	Body->SetRelativeScale3D(FVector(Scale));
	if (UAnimationAsset* Idle = IdleAnimation.LoadSynchronous())
	{
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body->OverrideAnimationData(Idle, true, true);
	}

	const UWeaponDataAsset* WeaponData = Data->DefaultWeapon.LoadSynchronous();
	USkeletalMesh* WeaponMesh = WeaponData ? WeaponData->WeaponSkeletalMesh.LoadSynchronous() : nullptr;
	Weapon->SetSkeletalMesh(WeaponMesh);
	if (WeaponMesh)
	{
		// 전투 캐릭터의 3인칭 무기와 같은 규칙: 무기 소켓 > 캐릭터 소켓, 몸 스케일은 되돌린다.
		FName Socket = WeaponData->ThirdPersonAttachSocketName;
		if (Socket.IsNone() || !Body->DoesSocketExist(Socket))
		{
			Socket = Data->WeaponAttachSocketName;
		}
		Weapon->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
		Weapon->SetRelativeLocation(FCombatRules::SanitizeVector(WeaponData->ThirdPersonLocationOffset, FVector::ZeroVector));
		Weapon->SetRelativeRotation(FCombatRules::SanitizeRotator(WeaponData->ThirdPersonRotationOffset, FRotator::ZeroRotator));
		Weapon->SetRelativeScale3D(FVector(1.f / Scale));
	}
	if (UTrueSyncCharacterLookAsset* Look = Data->LookAsset.LoadSynchronous())
	{
		if (Shading->GetLookAsset() != Look)
		{
			Shading->SetLookAsset(Look);
		}
		else
		{
			Shading->RefreshLook();
		}
	}
}
