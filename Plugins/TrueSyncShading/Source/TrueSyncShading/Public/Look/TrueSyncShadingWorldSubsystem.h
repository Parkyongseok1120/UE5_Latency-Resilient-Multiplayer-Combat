#pragma once

#include "CoreMinimal.h"
#include "Interfaces/Interface_PostProcessVolume.h"
#include "Look/TrueSyncLookTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "TrueSyncShadingWorldSubsystem.generated.h"

class ATrueSyncLookVolume;
class FTrueSyncShadingViewExtension;
class UDirectionalLightComponent;
class UMaterialParameterCollection;
class UTrueSyncLookProfile;
struct FPropertyChangedEvent;

/**
 * 월드마다 하나씩 생기는 룩 평가기.
 *
 * 매 프레임 (1) 씬의 태양을 찾고, (2) 시점 위치에서 기본 프로필과 Look Volume을 블렌드해
 * 최종 룩을 계산하고, (3) 그 값을 머티리얼 파라미터 컬렉션에 쓴다.
 *
 * 파라미터 컬렉션은 월드에 하나라서 뷰마다 다른 값을 줄 수 없다. 값은 직전 프레임에
 * 가장 먼저 그려진 시점(게임에서는 플레이어 카메라)을 기준으로 계산한다.
 *
 * 기본 프로필의 포스트 프로세스 설정은 이 서브시스템이 Unbound 볼륨처럼 직접 공급한다.
 */
UCLASS()
class TRUESYNCSHADING_API UTrueSyncShadingWorldSubsystem final
	: public UTickableWorldSubsystem
	, public IInterface_PostProcessVolume
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem Interface
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	//~ Begin FTickableGameObject Interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return true; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	//~ End FTickableGameObject Interface

	//~ Begin IInterface_PostProcessVolume Interface
	virtual bool EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint) override;
	virtual FPostProcessVolumeProperties GetProperties() const override;
#if DEBUG_POST_PROCESS_VOLUME_ENABLE
	virtual FString GetDebugName() const override;
#endif
	//~ End IInterface_PostProcessVolume Interface

	void RegisterLookVolume(ATrueSyncLookVolume* Volume);
	void UnregisterLookVolume(ATrueSyncLookVolume* Volume);

	/** 뷰 익스텐션이 뷰를 준비할 때 호출한다. 프레임마다 처음 들어온 시점만 쓴다. */
	void NotifyViewLocation(const FVector& ViewLocation);

	/** 지금 머티리얼로 넘어가고 있는 값. */
	UFUNCTION(BlueprintPure, Category = "TrueSync Shading")
	FTrueSyncResolvedLook GetResolvedLook() const { return ResolvedLook; }

	/**
	 * 시점이 주어진 위치에 있을 때의 룩. 볼륨 배치를 확인하는 도구와 테스트에서 쓴다.
	 * 머티리얼로 넘어가는 값(GetResolvedLook)은 바꾸지 않는다.
	 */
	UFUNCTION(BlueprintCallable, Category = "TrueSync Shading")
	FTrueSyncResolvedLook EvaluateLookAtLocation(FVector WorldLocation);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void LoadSettingsAssets();
	FTrueSyncSceneSun FindSceneSun(float DeltaTime);
	FTrueSyncResolvedLook EvaluateLook(const FTrueSyncSceneSun& Sun, const TOptional<FVector>& Location) const;
	void PushToParameterCollection();

#if WITH_EDITOR
	void HandleSettingsChanged(UObject* SettingsObject, FPropertyChangedEvent& PropertyChangedEvent);
#endif

	UPROPERTY(Transient)
	TObjectPtr<UTrueSyncLookProfile> DefaultProfile;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> ParameterCollection;

	TArray<TWeakObjectPtr<ATrueSyncLookVolume>> LookVolumes;

	TWeakObjectPtr<UDirectionalLightComponent> CachedSun;
	float SunSearchCountdown = 0.0f;

	TOptional<FVector> ViewLocation;
	uint64 ViewLocationFrame = 0;

	FTrueSyncResolvedLook ResolvedLook;

	TSharedPtr<FTrueSyncShadingViewExtension, ESPMode::ThreadSafe> ViewExtension;

	bool bSettingsAssetsLoaded = false;
	bool bWarnedMissingParameters = false;
};
