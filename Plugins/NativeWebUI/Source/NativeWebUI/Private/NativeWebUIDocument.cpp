// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIDocument.h"

#include "NativeWebUIData.h"
#include "NativeWebUIRuntime.h"
#include "NativeWebUIScript.h"

FNativeWebUIDocument::FNativeWebUIDocument(const Rml::String& Tag)
	: ElementDocument(Tag)
{
	// Lets markup show named values without a data-model attribute of its own.
	SetAttribute("data-model", Rml::String(FNativeWebUIRuntime::DataModelName));
}

FNativeWebUIDocument::~FNativeWebUIDocument() = default;

bool FNativeWebUIDocument::IsScriptRunning() const
{
	return Script && Script->IsRunning();
}

void FNativeWebUIDocument::LoadInlineScript(const Rml::String& Source, const Rml::String& Path, int)
{
	PendingScripts.Add({ Source, Path });
}

void FNativeWebUIDocument::LoadExternalScript(const Rml::String& Path)
{
	Rml::String Source;
	if (Rml::GetFileInterface()->LoadFile(Path, Source))
	{
		PendingScripts.Add({ MoveTemp(Source), Path });
	}
	else
	{
		UE_LOG(LogNativeWebUI, Error, TEXT("Could not read the script '%s'."), *FromRml(Path));
	}
}

void FNativeWebUIDocument::OnUpdate()
{
	if (Script)
	{
		Script->Update();
	}
	const TArray<FPendingScript> Scripts = MoveTemp(PendingScripts);
	for (const FPendingScript& Pending : Scripts)
	{
		if (!Script)
		{
			Script = MakeUnique<FNativeWebUIScript>(*this, Data.ToSharedRef());
		}
		Script->Run(Pending.Source, Pending.Path);
	}
}
