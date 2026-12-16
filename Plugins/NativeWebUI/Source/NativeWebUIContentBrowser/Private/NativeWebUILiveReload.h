// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"

struct FFileChangeData;
class FMonitoredProcess;
class SNotificationItem;

/** Builds React components when they are saved, and reloads the documents on screen when their files change. */
class FNativeWebUILiveReload
{
public:
	FNativeWebUILiveReload();
	~FNativeWebUILiveReload();
	UE_NONCOPYABLE(FNativeWebUILiveReload);

	void Watch(const FString& Directory);

private:
	void HandleChanges(const TArray<FFileChangeData>& Changes);
	bool Tick(float);
	void StartBuild(bool bSetUp);
	/** Asks before downloading the tools that components need. */
	void OfferSetup();
	void FinishSetup(bool bSucceeded);

	TArray<TPair<FString, FDelegateHandle>> Directories;
	FTSTicker::FDelegateHandle Ticker;
	TUniquePtr<FMonitoredProcess> Build;
	/** Set from the first time that setup is offered. */
	TSharedPtr<SNotificationItem> Setup;
	double LastChange = 0;
	bool bNeedsBuild = false;
	bool bNeedsReload = false;
};
