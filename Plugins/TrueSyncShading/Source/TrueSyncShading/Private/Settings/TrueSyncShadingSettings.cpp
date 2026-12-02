#include "Settings/TrueSyncShadingSettings.h"

#include "Settings/TrueSyncShadingCVars.h"

namespace TrueSyncShading
{
	TAutoConsoleVariable<int32> CVarEnable(
		TEXT("r.TrueSyncShading.Enable"), 1,
		TEXT("Runtime kill switch for the TrueSync Shading plugin (look evaluation, material parameters, debug views).\n")
		TEXT("0: Disabled\n1: Enabled (also requires the project setting)"),
		ECVF_RenderThreadSafe);

	TAutoConsoleVariable<int32> CVarDebugView(
		TEXT("r.TrueSyncShading.DebugView"), 0,
		TEXT("Debug visualization.\n0: Off\n1: Stencil zones (requires r.CustomDepth=3)"),
		ECVF_RenderThreadSafe);

	bool IsEnabled()
	{
		return CVarEnable.GetValueOnAnyThread() != 0 && UTrueSyncShadingSettings::Get()->bEnabled;
	}
}
