// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "RmlUiIncludes.h"

class FNativeWebUIData;
class FNativeWebUIScript;

/** A document that runs the scripts in its head. Like deferred scripts in a browser, they start once the whole document exists. */
class FNativeWebUIDocument final : public Rml::ElementDocument
{
public:
	explicit FNativeWebUIDocument(const Rml::String& Tag);
	virtual ~FNativeWebUIDocument() override;

	/** Gives scripts access to named values. Call before the document's first update. */
	void SetData(const TSharedRef<FNativeWebUIData>& InData) { Data = InData; }

	/** True while one of the document's scripts runs, including the native functions that it calls. */
	bool IsScriptRunning() const;

	virtual void LoadInlineScript(const Rml::String& Source, const Rml::String& Path, int Line) override;
	virtual void LoadExternalScript(const Rml::String& Path) override;

protected:
	virtual void OnUpdate() override;

private:
	struct FPendingScript
	{
		Rml::String Source;
		Rml::String Path;
	};
	TArray<FPendingScript> PendingScripts;

	TSharedPtr<FNativeWebUIData> Data;

	/** Created for the first script, so that documents without any cost nothing. */
	TUniquePtr<FNativeWebUIScript> Script;
};
