// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUILiveReload.h"

#include "DirectoryWatcherModule.h"
#include "Framework/Notifications/NotificationManager.h"
#include "IDirectoryWatcher.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/MonitoredProcess.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "SNativeWebUI.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "NativeWebUI"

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
		if (Setup && Setup->GetCompletionState() == SNotificationItem::CS_Pending)
		{
			FinishSetup(Build->GetReturnCode() == 0);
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
		if (FPaths::DirectoryExists(FPaths::ProjectDir() / TEXT("node_modules/native-web-ui")))
		{
			StartBuild(false);
		}
		else if (!Setup)
		{
			OfferSetup();
		}
	}
	if (bNeedsReload)
	{
		bNeedsReload = false;
		SNativeWebUI::ReloadDocuments();
	}
	return true;
}

/** Finds Node.js in the PATH, or where its installers put it. An editor opened from the Dock on macOS has a short PATH. */
static FString FindNode()
{
#if PLATFORM_WINDOWS
	const FString Name = TEXT("node.exe");
	TArray<FString> Folders = { FPlatformMisc::GetEnvironmentVariable(TEXT("ProgramFiles")) / TEXT("nodejs") };
#else
	const FString Name = TEXT("node");
	TArray<FString> Folders = { TEXT("/opt/homebrew/bin"), TEXT("/usr/local/bin"), TEXT("/usr/bin") };
#endif
	TArray<FString> Path;
	FPlatformMisc::GetEnvironmentVariable(TEXT("PATH")).ParseIntoArray(Path, FPlatformMisc::GetPathVarDelimiter());
	Folders.Insert(Path, 0);
	for (const FString& Folder : Folders)
	{
		const FString Node = Folder.TrimQuotes() / Name;
		if (!Folder.IsEmpty() && FPaths::FileExists(Node))
		{
			return Node;
		}
	}
	return FString();
}

void FNativeWebUILiveReload::StartBuild(bool bSetUp)
{
	const FString Node = FindNode();
	if (Node.IsEmpty())
	{
		UE_LOG(LogNativeWebUIEditor, Warning, TEXT("Node.js was not found, so React components were not built."));
		if (bSetUp)
		{
			FinishSetup(false);
		}
		return;
	}
	// The built scripts are reported as changes of their own.
	const FString Script = IPluginManager::Get().FindPlugin(TEXT("NativeWebUI"))->GetBaseDir() / TEXT("React/Build.mjs");
	Build = MakeUnique<FMonitoredProcess>(Node, FString::Printf(TEXT("\"%s\" \"%s\" %s"),
		*FPaths::ConvertRelativePathToFull(Script), *FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), bSetUp ? TEXT("setup") : TEXT("")), true);
	if (!Build->Launch())
	{
		Build.Reset();
		if (bSetUp)
		{
			FinishSetup(false);
		}
	}
}

void FNativeWebUILiveReload::OfferSetup()
{
	FNotificationInfo Info(LOCTEXT("SetupOffer", "Set up React for this project?"));
	Info.SubText = LOCTEXT("SetupDetails", "React components need tools that npm downloads into the project folder. This requires Node.js.");
	Info.bFireAndForget = false;
	Info.ButtonDetails.Emplace(LOCTEXT("SetUp", "Set Up"), FText::GetEmpty(), FSimpleDelegate::CreateLambda([this] {
		Setup->SetText(LOCTEXT("SettingUp", "Setting up React..."));
		Setup->SetSubText(FText::GetEmpty());
		Setup->SetCompletionState(SNotificationItem::CS_Pending);
		StartBuild(true);
	}), SNotificationItem::CS_None);
	Info.ButtonDetails.Emplace(LOCTEXT("NotNow", "Not Now"), FText::GetEmpty(), FSimpleDelegate::CreateLambda([this] {
		Setup->ExpireAndFadeout();
	}), SNotificationItem::CS_None);
	Setup = FSlateNotificationManager::Get().AddNotification(Info);
}

void FNativeWebUILiveReload::FinishSetup(bool bSucceeded)
{
	Setup->SetText(bSucceeded ? LOCTEXT("SetupDone", "React is ready") : LOCTEXT("SetupFailed", "React could not be set up"));
	Setup->SetSubText(bSucceeded ? FText::GetEmpty()
		: LOCTEXT("SetupHelp", "Check that Node.js is installed. The Output Log has the details. To try again, save a component."));
	Setup->SetCompletionState(bSucceeded ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	Setup->SetExpireDuration(bSucceeded ? 4.0f : 15.0f);
	Setup->ExpireAndFadeout();
	Setup.Reset();
}

#undef LOCTEXT_NAMESPACE
