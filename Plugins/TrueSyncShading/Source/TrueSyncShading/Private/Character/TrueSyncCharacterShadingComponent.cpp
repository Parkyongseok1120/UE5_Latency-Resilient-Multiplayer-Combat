#include "Character/TrueSyncCharacterShadingComponent.h"

#include "Character/TrueSyncCharacterLookAsset.h"
#include "Character/TrueSyncCharacterPrimitiveData.h"
#include "Components/MeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

const FName UTrueSyncCharacterShadingComponent::IgnoreComponentTag(TEXT("TrueSyncShadingIgnore"));

UTrueSyncCharacterShadingComponent::UTrueSyncCharacterShadingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// 애니메이션과 물리가 끝난 뒤의 본 위치를 읽는다.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	bTickInEditor = true;
}

void UTrueSyncCharacterShadingComponent::OnRegister()
{
	Super::OnRegister();

	bPendingRefresh = true;
	ApplyLook();
}

void UTrueSyncCharacterShadingComponent::OnUnregister()
{
	ResetLook();
	Super::OnUnregister();
}

void UTrueSyncCharacterShadingComponent::BeginPlay()
{
	Super::BeginPlay();

	// 여기서는 블루프린트가 만든 컴포넌트까지 모두 있다.
	bPendingRefresh = false;
	ApplyLook();
}

void UTrueSyncCharacterShadingComponent::TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bPendingRefresh)
	{
		bPendingRefresh = false;
		ApplyLook();
	}

	UpdateFaceAxes();
	UpdateTickEnabled();
}

void UTrueSyncCharacterShadingComponent::SetLookAsset(UTrueSyncCharacterLookAsset* NewLookAsset)
{
	if (LookAsset == NewLookAsset)
	{
		return;
	}

	LookAsset = NewLookAsset;
	if (IsRegistered())
	{
		ApplyLook();
	}
}

void UTrueSyncCharacterShadingComponent::RefreshLook()
{
	if (IsRegistered())
	{
		ApplyLook();
	}
}

void UTrueSyncCharacterShadingComponent::SetOverlayOverride(UMaterialInterface* OverrideMaterial)
{
	OverlayOverride = OverrideMaterial;
	ApplyOverlay();
}

void UTrueSyncCharacterShadingComponent::ClearOverlayOverride()
{
	OverlayOverride = nullptr;
	ApplyOverlay();
}

bool UTrueSyncCharacterShadingComponent::GetFaceAxes(FVector& OutHeadForward, FVector& OutHeadRight) const
{
	OutHeadForward = LastHeadForward;
	OutHeadRight = LastHeadRight;
	return bLookApplied && HeadSource.IsValid();
}

bool UTrueSyncCharacterShadingComponent::IsLookUsable() const
{
	return LookAsset != nullptr && GetOwner() != nullptr && !IsRunningDedicatedServer();
}

void UTrueSyncCharacterShadingComponent::GatherManagedMeshes(TArray<UMeshComponent*>& OutMeshes) const
{
	OutMeshes.Reset();

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	TInlineComponentArray<UMeshComponent*> AllMeshes(Owner);
	for (UMeshComponent* Mesh : AllMeshes)
	{
		// UMeshComponent에는 위젯 컴포넌트 같은 것도 들어 있어서 실제 메시만 고른다.
		const bool bIsCharacterMesh = Mesh->IsA<USkinnedMeshComponent>() || Mesh->IsA<UStaticMeshComponent>();
		if (bIsCharacterMesh && !Mesh->ComponentHasTag(IgnoreComponentTag))
		{
			OutMeshes.Add(Mesh);
		}
	}
}

void UTrueSyncCharacterShadingComponent::ApplyLook()
{
	// 에셋이나 메시 구성이 바뀌었을 수 있으므로 이전 적용을 먼저 걷어 낸다.
	ResetLook();

	if (!IsLookUsable())
	{
		UpdateTickEnabled();
		return;
	}

	TArray<UMeshComponent*> Meshes;
	GatherManagedMeshes(Meshes);

	const bool bWriteStencil = LookAsset->StencilZone != ETrueSyncStencilZone::None;
	const int32 StencilValue = bWriteStencil ? static_cast<int32>(LookAsset->StencilZone) : 0;

	HeadSource.Reset();
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetRenderCustomDepth(bWriteStencil);
		Mesh->SetCustomDepthStencilValue(StencilValue);
		Mesh->SetOverlayMaterialMaxDrawDistance(LookAsset->OutlineMaxDrawDistance);

		if (!HeadSource.IsValid() && !LookAsset->HeadBoneName.IsNone() && Mesh->DoesSocketExist(LookAsset->HeadBoneName))
		{
			HeadSource = Mesh;
		}
	}

	bLookApplied = true;
	ApplyOverlay();

	// 메시 구성이 바뀌었을 수 있으니 다음 갱신에서 얼굴 축을 반드시 다시 쓴다.
	LastHeadForward = FVector::ZeroVector;
	LastHeadRight = FVector::ZeroVector;
	UpdateFaceAxes();

#if WITH_EDITOR
	BoundLookAsset = LookAsset;
	LookChangedHandle = LookAsset->OnLookChanged.AddUObject(this, &ThisClass::RefreshLook);
#endif

	UpdateTickEnabled();
}

void UTrueSyncCharacterShadingComponent::ResetLook()
{
#if WITH_EDITOR
	if (UTrueSyncCharacterLookAsset* Bound = BoundLookAsset.Get())
	{
		Bound->OnLookChanged.Remove(LookChangedHandle);
	}
	BoundLookAsset.Reset();
	LookChangedHandle.Reset();
#endif

	if (!bLookApplied)
	{
		return;
	}
	bLookApplied = false;
	HeadSource.Reset();

	TArray<UMeshComponent*> Meshes;
	GatherManagedMeshes(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetRenderCustomDepth(false);
		Mesh->SetCustomDepthStencilValue(0);
		Mesh->SetOverlayMaterialMaxDrawDistance(0.0f);
	}

	// 아웃라인을 걷어 낸다. 히트 플래시 같은 임시 오버레이가 걸려 있으면 그것은 남는다.
	ApplyOverlay();
}

UMaterialInterface* UTrueSyncCharacterShadingComponent::GetDesiredOverlay(FName SlotName) const
{
	if (OverlayOverride)
	{
		return OverlayOverride;
	}
	if (bLookApplied && LookAsset)
	{
		return LookAsset->GetOutlineMaterialForSlot(SlotName);
	}
	return nullptr;
}

void UTrueSyncCharacterShadingComponent::ApplyOverlay()
{
	TArray<UMeshComponent*> Meshes;
	GatherManagedMeshes(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		// 엔진은 슬롯별 오버레이가 비어 있으면 메시 전체 오버레이를 대신 쓴다. 그래서 전체 오버레이는
		// 비워 두고 슬롯마다 직접 넣는다. 그래야 "이 슬롯은 아웃라인 없음"을 표현할 수 있다.
		// 두 함수 모두 값이 바뀔 때만 렌더 상태를 갱신한다.
		Mesh->SetOverlayMaterial(nullptr);

		const TArray<FName> SlotNames = Mesh->GetMaterialSlotNames();
		const int32 NumSlots = Mesh->GetNumMaterials();
		for (int32 SlotIndex = 0; SlotIndex < NumSlots; ++SlotIndex)
		{
			const FName SlotName = SlotNames.IsValidIndex(SlotIndex) ? SlotNames[SlotIndex] : FName();
			Mesh->SetOverlayMaterial(GetDesiredOverlay(SlotName), true, SlotIndex);
		}
	}
}

void UTrueSyncCharacterShadingComponent::UpdateFaceAxes()
{
	const USceneComponent* Source = HeadSource.Get();
	if (!bLookApplied || !Source || !LookAsset)
	{
		return;
	}

	const FTransform HeadTransform = Source->GetSocketTransform(LookAsset->HeadBoneName, RTS_World);
	const FVector HeadForward = HeadTransform.TransformVectorNoScale(
		UTrueSyncCharacterLookAsset::GetAxisVector(LookAsset->HeadForwardAxis));
	const FVector HeadRight = HeadTransform.TransformVectorNoScale(
		UTrueSyncCharacterLookAsset::GetAxisVector(LookAsset->HeadRightAxis));

	if (!HeadForward.Equals(LastHeadForward, 1.0e-4) || !HeadRight.Equals(LastHeadRight, 1.0e-4))
	{
		LastHeadForward = HeadForward;
		LastHeadRight = HeadRight;

		TArray<UMeshComponent*> Meshes;
		GatherManagedMeshes(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			Mesh->SetCustomPrimitiveDataVector4(
				TrueSyncShading::CharacterPrimitiveData::HeadForward, FVector4(HeadForward, 0.0));
			Mesh->SetCustomPrimitiveDataVector4(
				TrueSyncShading::CharacterPrimitiveData::HeadRight, FVector4(HeadRight, 0.0));
		}
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawFaceAxes)
	{
		if (const UWorld* World = GetWorld())
		{
			const FVector Origin = HeadTransform.GetLocation();
			DrawDebugDirectionalArrow(World, Origin, Origin + HeadForward * 30.0, 6.0f, FColor::Red, false, -1.0f, SDPG_Foreground, 1.0f);
			DrawDebugDirectionalArrow(World, Origin, Origin + HeadRight * 30.0, 6.0f, FColor::Green, false, -1.0f, SDPG_Foreground, 1.0f);
		}
	}
#endif
}

void UTrueSyncCharacterShadingComponent::UpdateTickEnabled()
{
	// 얼굴 축을 따라갈 머리 본이 있을 때만 매 프레임 돈다.
	const bool bNeedsTick = bPendingRefresh || (bLookApplied && HeadSource.IsValid());
	if (IsComponentTickEnabled() != bNeedsTick)
	{
		SetComponentTickEnabled(bNeedsTick);
	}
}
