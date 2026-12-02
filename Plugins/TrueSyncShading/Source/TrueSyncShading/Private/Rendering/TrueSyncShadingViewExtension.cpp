#include "Rendering/TrueSyncShadingViewExtension.h"

#include "Look/TrueSyncShadingWorldSubsystem.h"
#include "Rendering/TrueSyncDebugViewPass.h"
#include "SceneView.h"
#include "Settings/TrueSyncShadingCVars.h"

FTrueSyncShadingViewExtension::FTrueSyncShadingViewExtension(
	const FAutoRegister& AutoRegister,
	UWorld* InWorld,
	UTrueSyncShadingWorldSubsystem* InOwner)
	: FWorldSceneViewExtension(AutoRegister, InWorld)
	, Owner(InOwner)
{
}

bool FTrueSyncShadingViewExtension::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
{
	return TrueSyncShading::IsEnabled() && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
}

void FTrueSyncShadingViewExtension::SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView)
{
	// 씬 캡처와 반사 캡처는 메인 뷰보다 먼저 그려지므로, 룩의 기준 시점으로 삼지 않는다.
	if (InView.bIsSceneCapture || InView.bIsReflectionCapture || InView.bIsPlanarReflection)
	{
		return;
	}

	if (UTrueSyncShadingWorldSubsystem* Subsystem = Owner.Get())
	{
		Subsystem->NotifyViewLocation(InView.ViewLocation);
	}
}

void FTrueSyncShadingViewExtension::SubscribeToPostProcessingPass(
	EPostProcessingPass PassId,
	const FSceneView& View,
	FPostProcessingPassDelegateArray& InOutPassCallbacks,
	bool bIsPassEnabled)
{
	// AfterDOF는 TSR 이전이라 씬 컬러와 스텐실이 같은 해상도, 같은 지터를 쓰는 마지막 단계다.
	if (!bIsPassEnabled || PassId != EPostProcessingPass::AfterDOF)
	{
		return;
	}

	if (!View.Family || !View.Family->EngineShowFlags.PostProcessing)
	{
		return;
	}

	switch (static_cast<ETrueSyncDebugView>(TrueSyncShading::CVarDebugView.GetValueOnRenderThread()))
	{
	case ETrueSyncDebugView::StencilZones:
		InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateStatic(&TrueSyncShading::AddStencilZoneDebugPass));
		break;

	default:
		break;
	}
}
