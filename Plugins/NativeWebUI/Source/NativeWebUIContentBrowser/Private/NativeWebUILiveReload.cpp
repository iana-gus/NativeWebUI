// SPDX-License-Identifier: MIT

#include "NativeWebUILiveReload.h"

#include "DirectoryWatcherModule.h"
#include "IDirectoryWatcher.h"
#include "Misc/MonitoredProcess.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "SNativeWebUI.h"

DEFINE_LOG_CATEGORY_STATIC(LogNativeWebUIEditor, Log, All);

FNativeWebUILiveReload::FNativeWebUILiveReload()
	: Ticker(FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FNativeWebUILiveReload::Tick), 0.1f))
{
}

FNativeWebUILiveReload::~FNativeWebUILiveReload()
{
	FTSTicker::RemoveTicker(Ticker);
	FDirectoryWatcherModule* Module = FModuleManager::GetModulePtr<FDirectoryWatcherModule>("DirectoryWatcher");
	if (IDirectoryWatcher* Watcher = Module ? Module->Get() : nullptr)
	{
		for (const TPair<FString, FDelegateHandle>& Directory : Directories)
		{
			Watcher->UnregisterDirectoryChangedCallback_Handle(Directory.Key, Directory.Value);
		}
	}
}

void FNativeWebUILiveReload::Watch(const FString& Directory)
{
	FDelegateHandle Handle;
	IDirectoryWatcher* Watcher = FModuleManager::LoadModuleChecked<FDirectoryWatcherModule>("DirectoryWatcher").Get();
	if (Watcher && Watcher->RegisterDirectoryChangedCallback_Handle(
		Directory, IDirectoryWatcher::FDirectoryChanged::CreateRaw(this, &FNativeWebUILiveReload::HandleChanges), Handle))
	{
		Directories.Emplace(Directory, Handle);
	}
}

void FNativeWebUILiveReload::HandleChanges(const TArray<FFileChangeData>& Changes)
{
	for (const FFileChangeData& Change : Changes)
	{
		const FString Extension = FPaths::GetExtension(Change.Filename);
		const bool bIsSource = Extension == TEXT("tsx");
		if (bIsSource || Extension == TEXT("js") || Extension == TEXT("rml") || Extension == TEXT("rcss"))
		{
			(bIsSource ? bNeedsBuild : bNeedsReload) = true;
			LastChange = FPlatformTime::Seconds();
		}
	}
}

bool FNativeWebUILiveReload::Tick(float)
{
	if (Build && !Build->Update())
	{
		TArray<FString> Lines;
		Build->GetFullOutputWithoutDelegate().ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			UE_LOG(LogNativeWebUIEditor, Warning, TEXT("%s"), *Line);
		}
		Build.Reset();
	}

	// Saving a file can report several changes, and the first may come before it is complete.
	if (FPlatformTime::Seconds() - LastChange < 0.2)
	{
		return true;
	}
	if (bNeedsBuild && !Build)
	{
		bNeedsBuild = false;
		// The built scripts are then reported as changes of their own.
		const FString Script = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/BuildComponents.bat"));
		if (FPaths::FileExists(Script))
		{
			Build = MakeUnique<FMonitoredProcess>(TEXT("cmd.exe"), FString::Printf(TEXT("/c \"\"%s\"\""), *Script), true);
			if (!Build->Launch())
			{
				Build.Reset();
			}
		}
	}
	if (bNeedsReload)
	{
		bNeedsReload = false;
		SNativeWebUI::ReloadDocuments();
	}
	return true;
}
