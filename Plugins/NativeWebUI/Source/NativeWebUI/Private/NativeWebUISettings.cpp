// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUISettings.h"

#include "Misc/ConfigCacheIni.h"
#include "NativeWebUIInputConfig.h"

UNativeWebUISettings::UNativeWebUISettings()
	: DefaultInput(FSoftObjectPath(TEXT("/NativeWebUI/Input/DA_NativeWebUIInput.DA_NativeWebUIInput")))
{
}

void UNativeWebUISettings::PostInitProperties()
{
	Super::PostInitProperties();
	// Before 0.2, Default Input was called Input Config. A project that set it and has not saved the settings since keeps its choice.
	if (GConfig)
	{
		const FString Section = GetClass()->GetPathName();
		FString OldValue;
		FString NewValue;
		if (GConfig->GetString(*Section, TEXT("InputConfig"), OldValue, GetClass()->GetConfigName())
			&& !GConfig->GetString(*Section, TEXT("DefaultInput"), NewValue, GetClass()->GetConfigName()))
		{
			DefaultInput = TSoftObjectPtr<UNativeWebUIInputConfig>(FSoftObjectPath(OldValue));
		}
	}
}
