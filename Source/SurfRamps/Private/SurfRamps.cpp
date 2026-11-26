#include "SurfRamps.h"
#include "SurfRampConsole.h"

#define LOCTEXT_NAMESPACE "FSurfRampsModule"

void FSurfRampsModule::StartupModule()
{
	SurfRampConsole::RegisterCommands();
}

void FSurfRampsModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FSurfRampsModule, SurfRamps)
