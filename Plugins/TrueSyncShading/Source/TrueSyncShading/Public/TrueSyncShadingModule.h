#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TRUESYNCSHADING_API DECLARE_LOG_CATEGORY_EXTERN(LogTrueSyncShading, Log, All);

class FTrueSyncShadingModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
