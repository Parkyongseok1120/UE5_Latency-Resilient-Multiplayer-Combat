#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Scene.h"
#include "Look/TrueSyncLookTypes.h"
#include "TrueSyncLookProfile.generated.h"

/**
 * 한 구역(또는 시간대)의 룩 전체를 담는 에셋.
 *
 * 프로젝트 설정의 기본 룩으로 지정하거나 TrueSync Look Volume에 넣어 배치한다.
 * 에디터에서 값을 바꾸면 뷰포트에 바로 반영된다.
 */
UCLASS(BlueprintType)
class TRUESYNCSHADING_API UTrueSyncLookProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 캐릭터 머티리얼로 넘어가는 라이트, 그림자 틴트, 림. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character Light", meta = (ShowOnlyInnerProperties))
	FTrueSyncCharacterLightSettings CharacterLight;

	/**
	 * 톤매핑, 블룸, 노출, 컬러 그레이딩.
	 * 엔진의 PostProcessVolume과 같은 규칙으로 블렌드되며, 체크한 항목만 적용된다.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (ShowOnlyInnerProperties))
	FPostProcessSettings PostProcess;
};
