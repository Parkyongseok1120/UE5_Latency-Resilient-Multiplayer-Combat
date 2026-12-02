#include "Character/TrueSyncCharacterLookAsset.h"

#include "Materials/MaterialInterface.h"

UMaterialInterface* UTrueSyncCharacterLookAsset::GetOutlineMaterialForSlot(FName SlotName) const
{
	// 표에 있으면 그 값을 쓴다. 값이 비어 있는 것은 "이 슬롯은 아웃라인 없음"이라는 뜻이다.
	if (const TObjectPtr<UMaterialInterface>* SlotMaterial = OutlineMaterialBySlot.Find(SlotName))
	{
		return *SlotMaterial;
	}
	return OutlineMaterial;
}

FVector UTrueSyncCharacterLookAsset::GetAxisVector(ETrueSyncBoneAxis Axis)
{
	switch (Axis)
	{
	case ETrueSyncBoneAxis::PositiveX: return FVector::XAxisVector;
	case ETrueSyncBoneAxis::NegativeX: return -FVector::XAxisVector;
	case ETrueSyncBoneAxis::PositiveY: return FVector::YAxisVector;
	case ETrueSyncBoneAxis::NegativeY: return -FVector::YAxisVector;
	case ETrueSyncBoneAxis::PositiveZ: return FVector::ZAxisVector;
	case ETrueSyncBoneAxis::NegativeZ: return -FVector::ZAxisVector;
	default: return FVector::XAxisVector;
	}
}

#if WITH_EDITOR
void UTrueSyncCharacterLookAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	OnLookChanged.Broadcast();
}
#endif
