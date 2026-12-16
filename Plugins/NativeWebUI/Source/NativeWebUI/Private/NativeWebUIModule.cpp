// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIInspector.h"
#include "NativeWebUIRuntime.h"

class FNativeWebUIModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FCoreDelegates::OnEnginePreExit.AddStatic(&FNativeWebUIRuntime::Shutdown);
#if WITH_NATIVEWEBUI_INSPECTOR && WITH_EDITOR
		// Lists the inspector in the editor's Tools menu, which is made after this module starts.
		if (GIsEditor && !IsRunningCommandlet())
		{
			FCoreDelegates::GetOnPostEngineInit().AddStatic(&FNativeWebUIInspector::RegisterTab);
		}
#endif
	}
	virtual void ShutdownModule() override
	{
#if WITH_NATIVEWEBUI_INSPECTOR
		FNativeWebUIInspector::OnModuleShutdown();
#endif
		FNativeWebUIRuntime::Shutdown();
	}
};

IMPLEMENT_MODULE(FNativeWebUIModule, NativeWebUI)
