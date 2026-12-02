#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Rendering/TrueSyncStencilZone.h"
#include "TrueSyncCharacterLookAsset.generated.h"

class UMaterialInterface;

/** 본의 로컬 축. 어느 축이 얼굴 정면인지는 리그마다 다르다. */
UENUM(BlueprintType)
enum class ETrueSyncBoneAxis : uint8
{
	PositiveX UMETA(DisplayName = "+X"),
	NegativeX UMETA(DisplayName = "-X"),
	PositiveY UMETA(DisplayName = "+Y"),
	NegativeY UMETA(DisplayName = "-Y"),
	PositiveZ UMETA(DisplayName = "+Z"),
	NegativeZ UMETA(DisplayName = "-Z"),
};

/**
 * 캐릭터 한 종류의 셰이딩 설정. TrueSync Character Shading 컴포넌트에 넣어 쓴다.
 *
 * 표면의 색과 질감은 머티리얼 인스턴스가 정하고, 이 에셋은 메시 컴포넌트에 걸어야 하는 것
 * (아웃라인, 스텐실, 얼굴 축)만 담는다. 에디터에서 값을 바꾸면 이 에셋을 쓰는 캐릭터에 바로 반영된다.
 */
UCLASS(BlueprintType)
class TRUESYNCSHADING_API UTrueSyncCharacterLookAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * 인버티드 헐 아웃라인 머티리얼. 메시의 오버레이 머티리얼로 들어간다.
	 * 아래 표에 없는 모든 머티리얼 슬롯에 쓰인다. 색과 두께는 이 머티리얼 인스턴스에서 조정한다.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outline")
	TObjectPtr<UMaterialInterface> OutlineMaterial;

	/**
	 * 머티리얼 슬롯 이름별 아웃라인 머티리얼. 피부와 의상처럼 부위마다 색, 두께, ID 텍스처가 다를 때 쓴다.
	 * 슬롯을 넣고 값을 비워 두면 그 슬롯에는 아웃라인을 그리지 않는다 (눈, 눈썹, 하이라이트 등).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outline")
	TMap<FName, TObjectPtr<UMaterialInterface>> OutlineMaterialBySlot;

	/** 주어진 슬롯에 쓸 아웃라인 머티리얼. 아웃라인이 없는 슬롯이면 nullptr. */
	UMaterialInterface* GetOutlineMaterialForSlot(FName SlotName) const;

	/** 이 거리보다 멀면 아웃라인을 그리지 않는다. 0이면 제한이 없다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outline", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float OutlineMaxDrawDistance = 0.0f;

	/** 메시가 Custom Depth에 쓰는 스텐실 값. None이면 Custom Depth에 그리지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stencil")
	ETrueSyncStencilZone StencilZone = ETrueSyncStencilZone::Character;

	/** 머리 본(또는 소켓) 이름. 비워 두면 얼굴 축을 계산하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Face")
	FName HeadBoneName;

	/** 머리 본에서 얼굴 정면을 가리키는 축. 컴포넌트의 Draw Face Axes를 켜면 빨간 화살표로 보인다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Face")
	ETrueSyncBoneAxis HeadForwardAxis = ETrueSyncBoneAxis::PositiveY;

	/** 머리 본에서 캐릭터의 오른쪽을 가리키는 축. 초록 화살표로 보인다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Face")
	ETrueSyncBoneAxis HeadRightAxis = ETrueSyncBoneAxis::PositiveX;

	static FVector GetAxisVector(ETrueSyncBoneAxis Axis);

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	/** 에디터에서 값이 바뀌었을 때. 이 에셋을 쓰는 컴포넌트가 다시 적용한다. */
	FSimpleMulticastDelegate OnLookChanged;
#endif
};
