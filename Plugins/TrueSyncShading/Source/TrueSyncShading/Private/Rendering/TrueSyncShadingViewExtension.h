#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"

class UTrueSyncShadingWorldSubsystem;

/**
 * 월드 하나에 묶인 뷰 익스텐션. 서브시스템이 만들고 소유한다.
 *
 * 다른 월드(머티리얼 에디터 프리뷰, 썸네일 등)의 뷰에는 붙지 않는다.
 * 뷰별 상태를 들고 있지 않으므로 뷰가 여러 개여도 서로 값을 덮어쓰지 않는다.
 */
class FTrueSyncShadingViewExtension final : public FWorldSceneViewExtension
{
public:
	FTrueSyncShadingViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld, UTrueSyncShadingWorldSubsystem* InOwner);

	virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;

	virtual void SubscribeToPostProcessingPass(
		EPostProcessingPass PassId,
		const FSceneView& View,
		FPostProcessingPassDelegateArray& InOutPassCallbacks,
		bool bIsPassEnabled) override;

protected:
	virtual bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;

private:
	TWeakObjectPtr<UTrueSyncShadingWorldSubsystem> Owner;
};
