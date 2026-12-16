// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "RmlUiIncludes.h"

THIRD_PARTY_INCLUDES_START
#pragma push_macro("check")
#undef check
#include "quickjs.h"
#pragma pop_macro("check")
THIRD_PARTY_INCLUDES_END

class FNativeWebUIData;

/**
 * Runs one document's JavaScript. Scripts see the language itself, console, timers and the "ui" object, which creates and
 * changes elements. React/native.d.ts describes these functions. There is no file or network access.
 */
class FNativeWebUIScript
{
public:
	FNativeWebUIScript(Rml::ElementDocument& InDocument, const TSharedRef<FNativeWebUIData>& InData);
	~FNativeWebUIScript();
	UE_NONCOPYABLE(FNativeWebUIScript);

	void Run(const Rml::String& Source, const Rml::String& Path);

	/** Reports changed values and runs due timers. Call once per frame, outside event handling. */
	void Update();

	/** True while JavaScript runs, including the native functions that it calls. */
	bool IsRunning() const { return Depth > 0; }

private:
	class FListener;

	/** What a JavaScript element object refers to. It owns the element until that is first added to the document. */
	struct FNode
	{
		Rml::ElementPtr Owned;
		Rml::ObserverPtr<Rml::Element> Element;
	};

	struct FTimer
	{
		int32 Id;
		double Due;
		double Interval; // Negative if the timer runs once.
		JSValue Callback;
	};

	static FNativeWebUIScript& Get(JSContext* Context) { return *static_cast<FNativeWebUIScript*>(JS_GetContextOpaque(Context)); }

	void AddFunctions();
	JSValue NewNode(Rml::Element& Element);
	JSValue NewNode(Rml::ElementPtr Element);

	/** Returns null, with a JavaScript exception set, if the value is not an element that still exists. */
	FNode* GetNode(JSValueConst Value);

	JSValue InsertBefore(JSValueConst Parent, JSValueConst Child, JSValueConst Next);
	JSValue AddTimer(JSValueConst Callback, JSValueConst Delay, bool bRepeat);
	void RemoveTimer(int32 Id);

	void Call(JSValueConst Function, int32 NumArguments = 0, JSValueConst* Arguments = nullptr);

	/**
	 * Call before JavaScript runs. The outermost call starts the time limit and measures the stack from here, as the depth of the
	 * native stack differs between calls.
	 */
	void Enter();
	void Leave() { --Depth; }

	/** Frees a result or logs its exception. Then runs promise callbacks, unless JavaScript is still running further up the stack. */
	void Finish(JSValue Result);

	FString ToText(JSValueConst Value) const;
	Rml::String ToString(JSValueConst Value) const;
	void LogException();

	Rml::ElementDocument& Document;
	const TSharedRef<FNativeWebUIData> Data;
	uint32 SeenRevision;
	JSRuntime* Runtime;
	JSContext* Context;
	JSClassID ElementClass = 0;
	int32 Depth = 0;
	/** When the running JavaScript must stop, in FPlatformTime::Seconds, or 0 for no limit. */
	double Deadline = 0.0;
	/** The time limit stopped the running JavaScript. */
	bool bTimedOut = false;
	int32 LastTimerId = 0;
	TArray<FTimer> Timers;
	TSet<FListener*> Listeners;

	/** Rejected promises, with their reasons, that nothing has handled yet. */
	TArray<TPair<JSValue, JSValue>> Rejections;

	/** Removed elements live until the next update, because the event being handled may still refer to them. */
	Rml::Vector<Rml::ElementPtr> Removed;
};
