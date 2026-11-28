#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/** Every SurfRamps log line (LogTemp lines don't reach the packaged game's log). */
SURFRAMPS_API DECLARE_LOG_CATEGORY_EXTERN(LogSurfRamps, Log, All);

class FSurfRampsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
