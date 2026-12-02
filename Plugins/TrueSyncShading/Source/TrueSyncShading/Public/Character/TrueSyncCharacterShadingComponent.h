#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrueSyncCharacterShadingComponent.generated.h"

class UMaterialInterface;
class UMeshComponent;
class USceneComponent;
class UTrueSyncCharacterLookAsset;

/**
 * 캐릭터 액터에 붙여 Character Look 에셋을 메시에 적용하는 컴포넌트.
 *
 * 룩 에셋이 지정돼 있는 동안, 소유 액터의 스켈레탈·스태틱 메시 컴포넌트에서 아래 세 가지를
 * 이 컴포넌트가 관리한다. 메시 쪽에서 손으로 넣은 값은 덮어쓰이므로 여기서만 설정한다.
 *   - 오버레이 머티리얼 (아웃라인). 메시 전체 값은 비우고 머티리얼 슬롯별 값으로 넣는다.
 *   - Render Custom Depth, Custom Depth Stencil Value
 *   - Custom Primitive Data의 얼굴 축 (TrueSyncCharacterPrimitiveData.h)
 *
 * 관리에서 빼고 싶은 메시 컴포넌트에는 컴포넌트 태그 TrueSyncShadingIgnore를 단다.
 * 에디터 뷰포트에서도 동작한다.
 */
UCLASS(ClassGroup = (Rendering), meta = (BlueprintSpawnableComponent, DisplayName = "TrueSync Character Shading"))
class TRUESYNCSHADING_API UTrueSyncCharacterShadingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrueSyncCharacterShadingComponent();

	/** 관리 대상에서 제외할 메시 컴포넌트에 다는 태그. */
	static const FName IgnoreComponentTag;

	UFUNCTION(BlueprintCallable, Category = "TrueSync Shading")
	void SetLookAsset(UTrueSyncCharacterLookAsset* NewLookAsset);

	UFUNCTION(BlueprintPure, Category = "TrueSync Shading")
	UTrueSyncCharacterLookAsset* GetLookAsset() const { return LookAsset; }

	/** 메시 컴포넌트를 런타임에 추가하거나 바꾼 뒤(장비 교체 등) 호출한다. */
	UFUNCTION(BlueprintCallable, Category = "TrueSync Shading")
	void RefreshLook();

	/**
	 * 아웃라인 대신 다른 머티리얼을 잠시 오버레이로 쓴다 (히트 플래시 등).
	 * 오버레이 슬롯은 하나뿐이라, 다른 시스템이 메시에 직접 SetOverlayMaterial을 부르면 아웃라인이 사라진다.
	 */
	UFUNCTION(BlueprintCallable, Category = "TrueSync Shading")
	void SetOverlayOverride(UMaterialInterface* OverrideMaterial);

	/** 오버레이를 아웃라인(룩 에셋이 없으면 비어 있음)으로 되돌린다. */
	UFUNCTION(BlueprintCallable, Category = "TrueSync Shading")
	void ClearOverlayOverride();

	/**
	 * 지금 메시의 Custom Primitive Data에 들어가 있는 얼굴 축(월드 공간).
	 * 머리 본을 찾지 못해 얼굴 축을 쓰지 않고 있으면 false를 돌려준다.
	 */
	UFUNCTION(BlueprintPure, Category = "TrueSync Shading")
	bool GetFaceAxes(FVector& OutHeadForward, FVector& OutHeadRight) const;

	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TrueSync Shading")
	TObjectPtr<UTrueSyncCharacterLookAsset> LookAsset;

	/** 머리 위치에 얼굴 정면(빨강)과 오른쪽(초록) 화살표를 그린다. 룩 에셋의 축 설정을 맞출 때 쓴다. */
	UPROPERTY(EditAnywhere, Category = "TrueSync Shading|Debug")
	bool bDrawFaceAxes = false;

private:
	void ApplyLook();
	void ResetLook();
	void ApplyOverlay();
	UMaterialInterface* GetDesiredOverlay(FName SlotName) const;
	void UpdateFaceAxes();
	void UpdateTickEnabled();
	bool IsLookUsable() const;
	void GatherManagedMeshes(TArray<UMeshComponent*>& OutMeshes) const;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> OverlayOverride;

	/** 머리 본을 가진 컴포넌트. */
	TWeakObjectPtr<USceneComponent> HeadSource;

	/** 마지막으로 메시에 쓴 얼굴 축. 값이 같으면 다시 쓰지 않는다. */
	FVector LastHeadForward = FVector::ZeroVector;
	FVector LastHeadRight = FVector::ZeroVector;

	bool bLookApplied = false;

	/** 등록 직후에는 블루프린트가 만든 메시가 아직 없을 수 있어, 다음 틱에 한 번 더 적용한다. */
	bool bPendingRefresh = false;

#if WITH_EDITOR
	TWeakObjectPtr<UTrueSyncCharacterLookAsset> BoundLookAsset;
	FDelegateHandle LookChangedHandle;
#endif
};
