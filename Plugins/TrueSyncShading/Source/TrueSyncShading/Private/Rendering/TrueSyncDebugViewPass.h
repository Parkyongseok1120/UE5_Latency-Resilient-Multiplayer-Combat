#pragma once

#include "CoreMinimal.h"
#include "ScreenPass.h"

class FRDGBuilder;
class FSceneView;
struct FPostProcessMaterialInputs;

namespace TrueSyncShading
{
	/** 스텐실 존을 색으로 덮어 보여 준다 (r.TrueSyncShading.DebugView 1). */
	FScreenPassTexture AddStencilZoneDebugPass(
		FRDGBuilder& GraphBuilder,
		const FSceneView& View,
		const FPostProcessMaterialInputs& Inputs);
}
