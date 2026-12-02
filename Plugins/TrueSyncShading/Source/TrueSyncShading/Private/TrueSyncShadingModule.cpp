#include "TrueSyncShadingModule.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

DEFINE_LOG_CATEGORY(LogTrueSyncShading);

IMPLEMENT_MODULE(FTrueSyncShadingModule, TrueSyncShading)

void FTrueSyncShadingModule::StartupModule()
{
	// 셰이더 경로 매핑은 글로벌 셰이더가 컴파일되기 전에 끝나야 해서 모듈 로딩 단계가 PostConfigInit이다.
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("TrueSyncShading"));
	if (ensure(Plugin.IsValid()))
	{
		const FString ShaderDirectory = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders"));
		AddShaderSourceDirectoryMapping(TEXT("/Plugin/TrueSyncShading"), ShaderDirectory);
	}
}

void FTrueSyncShadingModule::ShutdownModule()
{
}
