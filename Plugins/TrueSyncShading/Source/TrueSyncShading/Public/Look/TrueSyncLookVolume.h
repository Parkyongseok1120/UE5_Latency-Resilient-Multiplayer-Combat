#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/Interface_PostProcessVolume.h"
#include "TrueSyncLookVolume.generated.h"

class UBoxComponent;
class UTrueSyncLookProfile;

/**
 * 룩 프로필을 공간에 배치하는 볼륨.
 *
 * 우선순위, 블렌드 반경, Unbound는 엔진 PostProcessVolume과 같은 의미다.
 * 프로필의 포스트 프로세스 설정은 엔진이 블렌드하고, 캐릭터 라이트 규칙은
 * UTrueSyncShadingWorldSubsystem이 같은 가중치로 블렌드한다.
 */
UCLASS(BlueprintType, meta = (DisplayName = "TrueSync Look Volume"))
class TRUESYNCSHADING_API ATrueSyncLookVolume : public AActor, public IInterface_PostProcessVolume
{
	GENERATED_BODY()

public:
	ATrueSyncLookVolume();

	//~ Begin AActor Interface
	virtual void PostRegisterAllComponents() override;
	virtual void PostUnregisterAllComponents() override;
	//~ End AActor Interface

	//~ Begin IInterface_PostProcessVolume Interface
	virtual bool EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint) override;
	virtual FPostProcessVolumeProperties GetProperties() const override;
#if DEBUG_POST_PROCESS_VOLUME_ENABLE
	virtual FString GetDebugName() const override;
#endif
	//~ End IInterface_PostProcessVolume Interface

	/** 박스 표면까지의 거리. 안쪽이면 0이다. */
	UFUNCTION(BlueprintPure, Category = "TrueSync Shading")
	float ComputeDistanceToBounds(const FVector& WorldLocation) const;

	/**
	 * 주어진 시점에서 이 볼륨이 갖는 가중치(0~1). 엔진 PostProcessVolume의 계산과 같다.
	 * 시점을 모르면(ViewLocation이 비어 있으면) Unbound 볼륨만 가중치를 갖는다.
	 */
	float ComputeBlendWeight(const TOptional<FVector>& ViewLocation) const;

	bool IsLookActive() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UBoxComponent> Bounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	TObjectPtr<UTrueSyncLookProfile> Profile;

	/** 겹칠 때 값이 큰 볼륨이 나중에 적용된다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	float Priority = 0.0f;

	/** 볼륨 바깥에서 룩이 서서히 섞이는 거리. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.0", UIMax = "6000.0", Units = "Centimeters"))
	float BlendRadius = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlendWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	bool bEnabled = true;

	/** 켜면 박스 크기와 관계없이 월드 전체에 적용된다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	bool bUnbound = false;
};
