#include "SurfRamps.h"
#include "SurfRampConsole.h"
#include "SurfRampPaintHooks.h"

DEFINE_LOG_CATEGORY(LogSurfRamps);

#define LOCTEXT_NAMESPACE "FSurfRampsModule"

void FSurfRampsModule::StartupModule()
{
	SurfRampConsole::RegisterCommands();
	SurfRampPaintHooks::Register();
}

void FSurfRampsModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FSurfRampsModule, SurfRamps)
