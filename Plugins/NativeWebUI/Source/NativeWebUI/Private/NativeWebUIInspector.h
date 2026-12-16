// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "RmlUiIncludes.h"

/** The inspector is left out of Shipping builds. */
#define WITH_NATIVEWEBUI_INSPECTOR (!UE_BUILD_SHIPPING)

#if WITH_NATIVEWEBUI_INSPECTOR

class FNativeWebUIData;
class FSlateWindowElementList;

/** Messages that RmlUi and scripts reported while working on one view. */
struct FNativeWebUILog
{
	struct FLine
	{
		ELogVerbosity::Type Verbosity = ELogVerbosity::Log;
		FString Text;
	};

	TArray<FLine> Lines;
	/** Changes whenever a line is added or the log is cleared. */
	uint32 Revision = 0;

	void Add(ELogVerbosity::Type Verbosity, const FString& Text);
	void Clear();
};

/** A view the inspector can show: one SNativeWebUI. */
class FNativeWebUIInspectable
{
public:
	virtual ~FNativeWebUIInspectable() = default;

	/** Null once RmlUi has stopped. */
	virtual Rml::Context* GetInspectedContext() const = 0;
	/** Null until a document has loaded. */
	virtual Rml::ElementDocument* GetInspectedDocument() const = 0;
	virtual FNativeWebUIData& GetInspectedData() const = 0;
	virtual FNativeWebUILog& GetInspectedLog() = 0;
	/** Draws the document again, after the inspector changed it. */
	virtual void MarkInspectedChanged() = 0;

	/** Where the widget was last painted, in Slate's desktop space, and when. */
	FGeometry PaintGeometry;
	uint64 PaintFrame = 0;
	/** Unique for the life of the process, so the inspector can tell a new view from one that took a freed address. */
	uint32 InspectorId = 0;
};

/** The element inspector: a window that shows the elements, styles, values and log of each Native Web UI widget. Game thread only. */
class FNativeWebUIInspector
{
public:
	static void Register(FNativeWebUIInspectable& View);
	static void Unregister(FNativeWebUIInspectable& View);
	static const TArray<FNativeWebUIInspectable*>& GetViews();
	static FNativeWebUIInspectable* FindView(uint32 InspectorId);

	/** Opens the inspector: a tab in the editor, a window in a game. */
	static void Open();

	/** Makes the inspector's tab known. In the editor, this lists it in Tools > Instrumentation > Debug. */
	static void RegisterTab();

	/** The inspector's tab. */
	static const FName TabName;

	/** The element drawn with its boxes over the game. */
	static void SetHighlight(FNativeWebUIInspectable* View, Rml::Element* Element);
	static Rml::Element* GetHighlight();

	/** Draws the highlight if it belongs to this view, and notes where the view was painted. Returns the next free layer. */
	static int32 Paint(FNativeWebUIInspectable& View, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId);

	/**
	 * The innermost visible element at a point in Slate's desktop space, among the views painted in the last frames, ignoring
	 * pointer-events so that HUDs can be inspected. Sets OutView to its view. OnlyView, if set, limits the search to one view.
	 */
	static Rml::Element* FindElementAt(FVector2f ScreenPosition, FNativeWebUIInspectable*& OutView,
		const FNativeWebUIInspectable* OnlyView = nullptr);

	/** In pick mode, the element under the mouse is highlighted, and a click selects it. Escape stops. */
	static void StartPicking(TFunction<void(FNativeWebUIInspectable*, Rml::Element*)> OnPicked);
	static void StopPicking();
	static bool IsPicking();

	/** Closes the inspector and forgets its tab. */
	static void OnModuleShutdown();

	/** Called before RmlUi stops, which frees every element. */
	static void OnRuntimeShutdown();
	static FSimpleMulticastDelegate OnShutdown;

	/** The number of messages kept for each view. */
	static constexpr int32 MaxLogLines = 500;
};

#endif
