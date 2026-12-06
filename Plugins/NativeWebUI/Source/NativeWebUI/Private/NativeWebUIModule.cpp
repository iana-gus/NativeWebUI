// SPDX-License-Identifier: MIT

#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIInspector.h"
#include "NativeWebUIRuntime.h"

class FNativeWebUIModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override { FCoreDelegates::OnEnginePreExit.AddStatic(&FNativeWebUIRuntime::Shutdown); }
	virtual void ShutdownModule() override
	{
#if WITH_NATIVEWEBUI_INSPECTOR
		FNativeWebUIInspector::OnModuleShutdown();
#endif
		FNativeWebUIRuntime::Shutdown();
	}
};

IMPLEMENT_MODULE(FNativeWebUIModule, NativeWebUI)
