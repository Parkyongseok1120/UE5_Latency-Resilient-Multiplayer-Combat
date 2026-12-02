#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

/** r.TrueSyncShading.DebugView 값. */
enum class ETrueSyncDebugView : int32
{
	Off = 0,
	StencilZones = 1,
};

namespace TrueSyncShading
{
	extern TAutoConsoleVariable<int32> CVarEnable;
	extern TAutoConsoleVariable<int32> CVarDebugView;

	/** 프로젝트 설정과 콘솔 변수를 함께 본 결과. 어느 스레드에서 불러도 된다. */
	bool IsEnabled();
}
