// SPDX-License-Identifier: MIT

#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIRuntime.h"

class FNativeWebUIModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override { FCoreDelegates::OnEnginePreExit.AddStatic(&FNativeWebUIRuntime::Shutdown); }
	virtual void ShutdownModule() override { FNativeWebUIRuntime::Shutdown(); }
};

IMPLEMENT_MODULE(FNativeWebUIModule, NativeWebUI)
