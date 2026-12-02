#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TrueSyncShadingSettings.generated.h"

class UMaterialParameterCollection;
class UTrueSyncLookProfile;

/**
 * Project Settings > Plugins > TrueSync Shading.
 *
 * 프로젝트 단위로 저장되는 선택만 여기에 둔다. 세션 중에만 쓰는 토글과 디버그 뷰는
 * 콘솔 변수(r.TrueSyncShading.*)다. UDeveloperSettingsBackedByCVars를 쓰지 않는 이유:
 * 그 클래스는 시작할 때 콘솔 변수 값을 프로퍼티에 덮어써서, ini에 저장한 값이 유지되지 않는다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "TrueSync Shading"))
class TRUESYNCSHADING_API UTrueSyncShadingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UTrueSyncShadingSettings* Get() { return GetDefault<UTrueSyncShadingSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	/** 끄면 룩 평가, 머티리얼 파라미터 갱신, 디버그 뷰가 모두 멈춘다. */
	UPROPERTY(Config, EditAnywhere, Category = "General")
	bool bEnabled = true;

	/** Look Volume이 없는 곳에 적용되는 기본 룩. 포스트 프로세스 설정은 가장 낮은 우선순위로 들어간다. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	TSoftObjectPtr<UTrueSyncLookProfile> DefaultLookProfile;

	/**
	 * 캐릭터 머티리얼이 읽는 Material Parameter Collection.
	 * 지정하면 플러그인이 쓰는 파라미터(TS_*)가 컬렉션에 자동으로 추가된다.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	TSoftObjectPtr<UMaterialParameterCollection> GlobalParameterCollection;
};
