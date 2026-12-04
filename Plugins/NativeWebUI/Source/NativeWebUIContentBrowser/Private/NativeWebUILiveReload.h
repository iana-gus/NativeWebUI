// SPDX-License-Identifier: MIT

#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"

struct FFileChangeData;
class FMonitoredProcess;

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

	TArray<TPair<FString, FDelegateHandle>> Directories;
	FTSTicker::FDelegateHandle Ticker;
	TUniquePtr<FMonitoredProcess> Build;
	double LastChange = 0;
	bool bNeedsBuild = false;
	bool bNeedsReload = false;
};
