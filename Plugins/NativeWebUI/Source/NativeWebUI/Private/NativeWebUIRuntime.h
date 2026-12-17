// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "NativeWebUIInspector.h"
#include "RmlUiIncludes.h"

class FNativeWebUIMaterials;
class FNativeWebUIRenderer;

DECLARE_LOG_CATEGORY_EXTERN(LogNativeWebUI, Log, All);

inline FString FromRml(const Rml::String& Value) { return FString(UTF8_TO_TCHAR(Value.c_str())); }
inline Rml::String ToRml(const FString& Value) { return Rml::String(TCHAR_TO_UTF8(*Value)); }

/** What RmlUi reports while it works on one view. */
struct FNativeWebUIOutput
{
	FString Cursor;

	/** The text caret, in pixels relative to the view. */
	FBox2f Caret = FBox2f(ForceInit);

	/** True if the markup contains text for translation. */
	bool bHasTranslations = false;

	/** Something may have changed what the document shows since it was last drawn. */
	bool bChanged = true;

#if WITH_NATIVEWEBUI_INSPECTOR
	/** What RmlUi and scripts reported for this view, for the inspector. */
	FNativeWebUILog Log;
#endif
};

/** Owns the process-wide RmlUi state. Game thread only. Starts on first use and stops before UObjects are torn down. */
class FNativeWebUIRuntime
{
public:
	/** Returns the runtime, starting it if needed, or null once the engine is exiting. */
	static FNativeWebUIRuntime* Get();
	static bool IsRunning();
	static void Shutdown();

	~FNativeWebUIRuntime();

	FNativeWebUIRenderer& GetRenderer() { return *Renderer; }
	FNativeWebUIMaterials& GetMaterials() { return *Materials; }
	bool LoadFont(const FString& Path, const FString& Family, bool bBold, bool bItalic, bool bIsFallback = false);

	/**
	 * Converts an authoring path to a file name. "/Game/UI/Hud.rml" and "/PluginName/Hud.rml" use Unreal's mount points;
	 * a path without a leading slash is relative to the project's Content folder.
	 */
	static FString ResolvePath(const FString& Path);

	/** Every document uses this data model, so markup needs no data-model attribute. */
	static constexpr const char* DataModelName = "ui";

	/** Marks an event sent by the game, which only the innermost script listener receives. Scripts do not see it. */
	static constexpr const char* GameEventParameter = "native_web_ui_from_game";

	/** Belongs to the view that is loading, processing input or updating. */
	FNativeWebUIOutput* Output = nullptr;

	/** Notes that the active view's document may look different, so it must be drawn again. */
	void MarkChanged()
	{
		if (Output)
		{
			Output->bChanged = true;
		}
	}

	/** Writes to the Output Log and, outside Shipping, keeps the message for the inspector with the active view's log. */
	static void Report(ELogVerbosity::Type Verbosity, const FString& Text);

	/** True while a design-time preview loads a document. Nothing sets its values, so styles made from them are often invalid. */
	static inline bool bIsLoadingPreview = false;

	/** The style property nav-adjust. Its value horizontal makes left and right on an element the game's instead of navigation. */
	Rml::PropertyId NavAdjustProperty = Rml::PropertyId::Invalid;
	static constexpr int NavAdjustHorizontal = 1;

private:
	FNativeWebUIRuntime();

	TUniquePtr<Rml::SystemInterface> System;
	TUniquePtr<Rml::FileInterface> Files;
	TUniquePtr<Rml::FontEngineInterface> Fonts;
	TUniquePtr<FNativeWebUIRenderer> Renderer;
	TUniquePtr<Rml::ElementInstancer> DocumentInstancer;
	/** Released after RmlUi shuts down, which releases the elements that use it. */
	TUniquePtr<FNativeWebUIMaterials> Materials;
};
