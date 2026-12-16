// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIScript.h"

#include "Dom/JsonValue.h"
#include "NativeWebUIBinding.h"
#include "NativeWebUISettings.h"
#include "NativeWebUIRuntime.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

class FNativeWebUIScript::FListener final : public Rml::EventListener
{
public:
	FListener(FNativeWebUIScript& InScript, JSValueConst InCallback)
		: Script(&InScript), Callback(JS_DupValue(InScript.Context, InCallback))
	{
		Script->Listeners.Add(this);
	}

	virtual void ProcessEvent(Rml::Event& Event) override
	{
		if (!Script)
		{
			return;
		}
		JSContext* Js = Script->Context;
		JSValue Argument = JS_NewObject(Js);
		for (const auto& [Name, Value] : Event.GetParameters())
		{
			if (Name == FNativeWebUIRuntime::GameEventParameter)
			{
				continue;
			}
			double Number = 0;
			const bool bIsText = Value.GetType() == Rml::Variant::STRING;
			JS_SetPropertyStr(Js, Argument, Name.c_str(), Value.GetType() == Rml::Variant::BOOL ? JS_NewBool(Js, Value.Get<bool>())
				: !bIsText && Value.GetInto(Number) ? JS_NewFloat64(Js, Number)
				: JS_NewString(Js, Value.Get<Rml::String>().c_str()));
		}
		JS_SetPropertyStr(Js, Argument, "type", JS_NewString(Js, Event.GetType().c_str()));
		if (Event.GetParameters().count(FNativeWebUIRuntime::GameEventParameter) > 0)
		{
			// Only the innermost listener acts on an event from the game, and the game learns that it was used.
			Event.StopPropagation();
		}
		Script->Call(Callback, 1, &Argument);
		JS_FreeValue(Js, Argument);
	}

	virtual void OnDetach(Rml::Element*) override
	{
		Release();
		delete this;
	}

	/** Lets go of the script, which may end before the element does. */
	void Release()
	{
		if (Script)
		{
			Script->Listeners.Remove(this);
			JS_FreeValue(Script->Context, Callback);
			Script = nullptr;
		}
	}

private:
	FNativeWebUIScript* Script;
	JSValue Callback;
};

FNativeWebUIScript::FNativeWebUIScript(Rml::ElementDocument& InDocument, const TSharedRef<FNativeWebUIData>& InData)
	: Document(InDocument), Data(InData), SeenRevision(InData->GetBinding().GetRevision()), Runtime(JS_NewRuntime()), Context(JS_NewContext(Runtime))
{
	JS_SetContextOpaque(Context, this);
	JS_SetHostPromiseRejectionTracker(Runtime, [](JSContext* Js, JSValueConst Promise, JSValueConst Reason, bool bIsHandled, void*) {
		TArray<TPair<JSValue, JSValue>>& Rejections = Get(Js).Rejections;
		if (!bIsHandled)
		{
			Rejections.Emplace(JS_DupValue(Js, Promise), JS_DupValue(Js, Reason));
			return;
		}
		const int32 Index = Rejections.IndexOfByPredicate([&](const auto& Pair) { return JS_IsStrictEqual(Js, Pair.Key, Promise); });
		if (Index != INDEX_NONE)
		{
			JS_FreeValue(Js, Rejections[Index].Key);
			JS_FreeValue(Js, Rejections[Index].Value);
			Rejections.RemoveAt(Index);
		}
	}, nullptr);
	JS_SetInterruptHandler(Runtime, [](JSContext*, void* Opaque) -> int {
		FNativeWebUIScript& Script = *static_cast<FNativeWebUIScript*>(Opaque);
		Script.bTimedOut |= Script.Deadline > 0.0 && FPlatformTime::Seconds() > Script.Deadline;
		return Script.bTimedOut ? 1 : 0;
	}, this);
	AddFunctions();
	// After the context's own allocations, so that a small limit cannot prevent the engine from starting.
	const int32 MemoryLimit = GetDefault<UNativeWebUISettings>()->ScriptMemoryLimit;
	if (MemoryLimit > 0)
	{
		JS_SetMemoryLimit(Runtime, static_cast<size_t>(MemoryLimit) * 1024 * 1024);
	}
}

FNativeWebUIScript::~FNativeWebUIScript()
{
	Removed.clear();
	for (FListener* Listener : Listeners.Array())
	{
		Listener->Release();
	}
	for (const FTimer& Timer : Timers)
	{
		JS_FreeValue(Context, Timer.Callback);
	}
	for (const TPair<JSValue, JSValue>& Rejection : Rejections)
	{
		JS_FreeValue(Context, Rejection.Key);
		JS_FreeValue(Context, Rejection.Value);
	}
	JS_FreeContext(Context);
	JS_FreeRuntime(Runtime);
}

void FNativeWebUIScript::Run(const Rml::String& Source, const Rml::String& Path)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Script.Run");
	// Scripts can change anything in the document.
	FNativeWebUIRuntime::Get()->MarkChanged();
	Enter();
	const JSValue Result = JS_Eval(Context, Source.c_str(), Source.size(), Path.c_str(), JS_EVAL_TYPE_GLOBAL);
	Leave();
	Finish(Result);
}

void FNativeWebUIScript::Update()
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Script.Update");
	Rml::Vector<Rml::ElementPtr>().swap(Removed);

	if (SeenRevision != Data->GetBinding().GetRevision())
	{
		// Names the values that changed, so that only what shows them renders again.
		Rml::Dictionary Parameters;
		if (const TOptional<TArray<FString>> Names = Data->GetBinding().GetChangesSince(SeenRevision))
		{
			TArray<TSharedPtr<FJsonValue>> Array;
			for (const FString& Name : *Names)
			{
				Array.Add(MakeShared<FJsonValueString>(Name));
			}
			FString Json;
			FJsonSerializer::Serialize(Array, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json));
			Parameters["names"] = ToRml(Json);
		}
		SeenRevision = Data->GetBinding().GetRevision();
		Document.DispatchEvent("valuechange", Parameters, false, false);
	}

	const double Now = FPlatformTime::Seconds();
	TArray<int32> DueIds;
	for (const FTimer& Timer : Timers)
	{
		if (Timer.Due <= Now)
		{
			DueIds.Add(Timer.Id);
		}
	}
	for (const int32 Id : DueIds)
	{
		// An earlier callback may have cleared this timer.
		if (FTimer* Timer = Timers.FindByPredicate([Id](const FTimer& Other) { return Other.Id == Id; }))
		{
			const JSValue Callback = JS_DupValue(Context, Timer->Callback);
			if (Timer->Interval < 0)
			{
				RemoveTimer(Id);
			}
			else
			{
				Timer->Due = Now + Timer->Interval;
			}
			Call(Callback);
			JS_FreeValue(Context, Callback);
		}
	}
}

void FNativeWebUIScript::AddFunctions()
{
	const JSValue Global = JS_GetGlobalObject(Context);
	const auto AddFunction = [this](JSValueConst Object, const char* Name, int32 NumArguments, JSCFunction* Function) {
		JS_SetPropertyStr(Context, Object, Name, JS_NewCFunction(Context, Function, Name, NumArguments));
	};

	const JSValue Console = JS_NewObject(Context);
	const char* const ConsoleNames[] = { "log", "info", "debug", "warn", "error" };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ConsoleNames); ++Index)
	{
		const auto Write = [](JSContext* Js, JSValueConst, int Num, JSValueConst* Args, int Type) {
			const FString Text = FString::JoinBy(MakeArrayView(Args, Num), TEXT(" "), [Js](JSValueConst Arg) { return Get(Js).ToText(Arg); });
			FNativeWebUIRuntime::Report(Type == 4 ? ELogVerbosity::Error : Type == 3 ? ELogVerbosity::Warning : ELogVerbosity::Log, Text);
			return JS_UNDEFINED;
		};
		JS_SetPropertyStr(Context, Console, ConsoleNames[Index],
			JS_NewCFunctionMagic(Context, Write, ConsoleNames[Index], 0, JS_CFUNC_generic_magic, Index));
	}
	JS_SetPropertyStr(Context, Global, "console", Console);

	AddFunction(Global, "setTimeout", 2, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) { return Get(Js).AddTimer(Args[0], Args[1], false); });
	AddFunction(Global, "setInterval", 2, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) { return Get(Js).AddTimer(Args[0], Args[1], true); });
	for (const char* Name : { "clearTimeout", "clearInterval" })
	{
		AddFunction(Global, Name, 1, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
			int32 Id = 0;
			if (JS_ToInt32(Js, &Id, Args[0]))
			{
				return JS_EXCEPTION;
			}
			Get(Js).RemoveTimer(Id);
			return JS_UNDEFINED;
		});
	}

	// Named like Unreal's macro, so that Unreal finds the texts to translate in scripts too.
	AddFunction(Global, "NSLOCTEXT", 3, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		FNativeWebUIScript& Script = Get(Js);
		const auto GetArgument = [&](int32 Index) { return FromRml(Script.ToString(Args[Index])); };
		return JS_NewString(Js, ToRml(FText::AsLocalizable_Advanced(GetArgument(0), GetArgument(1), GetArgument(2)).ToString()).c_str());
	});

	const JSValue Ui = JS_NewObject(Context);
	AddFunction(Ui, "getElementById", 1, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		// Shows how much of a script's time is spent in RmlUi.
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.getElementById");
		FNativeWebUIScript& Script = Get(Js);
		Rml::Element* Element = Script.Document.GetElementById(Script.ToString(Args[0]));
		return Element ? Script.NewNode(*Element) : JS_NULL;
	});
	AddFunction(Ui, "createElement", 1, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.createElement");
		FNativeWebUIScript& Script = Get(Js);
		return Script.NewNode(Script.Document.CreateElement(Script.ToString(Args[0])));
	});
	AddFunction(Ui, "createText", 1, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.createText");
		FNativeWebUIScript& Script = Get(Js);
		return Script.NewNode(Script.Document.CreateTextNode(Script.ToString(Args[0])));
	});
	// Values cross over as JSON arrays with one item, because Unreal only reads and writes JSON inside an array or object.
	AddFunction(Ui, "getValue", 1, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.getValue");
		FNativeWebUIScript& Script = Get(Js);
		const TSharedPtr<FJsonValue> Value = Script.Data->GetValue(FromRml(Script.ToString(Args[0])));
		if (!Value)
		{
			return JS_NULL;
		}
		FString Json;
		FJsonSerializer::Serialize(TArray<TSharedPtr<FJsonValue>>{ Value }, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json));
		return JS_NewString(Js, ToRml(Json).c_str());
	});
	AddFunction(Ui, "sendEvent", 2, [](JSContext* Js, JSValueConst, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.sendEvent");
		FNativeWebUIScript& Script = Get(Js);
		TArray<TSharedPtr<FJsonValue>> Values;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FromRml(Script.ToString(Args[1]))), Values))
		{
			return JS_ThrowTypeError(Js, "The event's value is not a JSON array");
		}
		Script.Data->GetBinding().PendingEvents.Emplace(FromRml(Script.ToString(Args[0])), Values.IsEmpty() ? nullptr : Values[0]);
		return JS_UNDEFINED;
	});
	JS_SetPropertyStr(Context, Global, "ui", Ui);
	JS_FreeValue(Context, Global);

	JS_NewClassID(Runtime, &ElementClass);
	JSClassDef Class = {};
	Class.class_name = "Element";
	Class.finalizer = [](JSRuntime*, JSValueConst Value) {
		JSClassID ClassId;
		delete static_cast<FNode*>(JS_GetAnyOpaque(Value, &ClassId));
	};
	JS_NewClass(Runtime, ElementClass, &Class);

	const JSValue Element = JS_NewObject(Context);
	AddFunction(Element, "setAttribute", 2, [](JSContext* Js, JSValueConst This, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.setAttribute");
		FNativeWebUIScript& Script = Get(Js);
		FNode* Node = Script.GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		if (JS_IsNull(Args[1]))
		{
			Node->Element->RemoveAttribute(Script.ToString(Args[0]));
		}
		else
		{
			Node->Element->SetAttribute(Script.ToString(Args[0]), Script.ToString(Args[1]));
		}
		return JS_UNDEFINED;
	});
	AddFunction(Element, "setStyle", 2, [](JSContext* Js, JSValueConst This, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.setStyle");
		FNativeWebUIScript& Script = Get(Js);
		FNode* Node = Script.GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		if (JS_IsNull(Args[1]))
		{
			Node->Element->RemoveProperty(Script.ToString(Args[0]));
		}
		else
		{
			Node->Element->SetProperty(Script.ToString(Args[0]), Script.ToString(Args[1]));
		}
		return JS_UNDEFINED;
	});
	AddFunction(Element, "setText", 1, [](JSContext* Js, JSValueConst This, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.setText");
		FNativeWebUIScript& Script = Get(Js);
		FNode* Node = Script.GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		Rml::ElementText* Text = rmlui_dynamic_cast<Rml::ElementText*>(Node->Element.get());
		if (!Text)
		{
			return JS_ThrowTypeError(Js, "setText only works on text created with createText");
		}
		Text->SetText(Script.ToString(Args[0]));
		return JS_UNDEFINED;
	});
	AddFunction(Element, "insertBefore", 2, [](JSContext* Js, JSValueConst This, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.insertBefore");
		return Get(Js).InsertBefore(This, Args[0], Args[1]);
	});
	AddFunction(Element, "remove", 0, [](JSContext* Js, JSValueConst This, int, JSValueConst*) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.remove");
		FNativeWebUIScript& Script = Get(Js);
		FNode* Node = Script.GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		Rml::Element* Parent = Node->Element->GetParentNode();
		if (Parent && Node->Element.get() != &Script.Document)
		{
			Script.Removed.push_back(Parent->RemoveChild(Node->Element.get()));
		}
		return JS_UNDEFINED;
	});
	AddFunction(Element, "focus", 0, [](JSContext* Js, JSValueConst This, int, JSValueConst*) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.focus");
		FNode* Node = Get(Js).GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		Node->Element->Focus(true);
		return JS_UNDEFINED;
	});
	AddFunction(Element, "addEventListener", 2, [](JSContext* Js, JSValueConst This, int, JSValueConst* Args) {
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Native.addEventListener");
		FNativeWebUIScript& Script = Get(Js);
		FNode* Node = Script.GetNode(This);
		if (!Node)
		{
			return JS_EXCEPTION;
		}
		// Events sent by the game have lower-case names, as RmlUi's own do.
		Node->Element->AddEventListener(Rml::StringUtilities::ToLower(Script.ToString(Args[0])), new FListener(Script, Args[1]));
		return JS_UNDEFINED;
	});
	JS_SetClassProto(Context, ElementClass, Element);
	JS_SetPropertyStr(Context, Ui, "document", NewNode(Document));
}

JSValue FNativeWebUIScript::NewNode(Rml::Element& Element)
{
	const JSValue Object = JS_NewObjectClass(Context, ElementClass);
	JS_SetOpaque(Object, new FNode{ nullptr, Element.GetObserverPtr() });
	return Object;
}

JSValue FNativeWebUIScript::NewNode(Rml::ElementPtr Element)
{
	if (!Element)
	{
		return JS_ThrowTypeError(Context, "Could not create the element");
	}
	const JSValue Object = NewNode(*Element);
	static_cast<FNode*>(JS_GetOpaque(Object, ElementClass))->Owned = std::move(Element);
	return Object;
}

FNativeWebUIScript::FNode* FNativeWebUIScript::GetNode(JSValueConst Value)
{
	FNode* Node = static_cast<FNode*>(JS_GetOpaque2(Context, Value, ElementClass));
	if (Node && !Node->Element)
	{
		JS_ThrowTypeError(Context, "This element no longer exists");
		return nullptr;
	}
	return Node;
}

JSValue FNativeWebUIScript::InsertBefore(JSValueConst Parent, JSValueConst Child, JSValueConst Next)
{
	FNode* ParentNode = GetNode(Parent);
	FNode* ChildNode = ParentNode ? GetNode(Child) : nullptr;
	FNode* NextNode = ChildNode && !JS_IsNull(Next) ? GetNode(Next) : nullptr;
	if (!ChildNode || (!NextNode && !JS_IsNull(Next)))
	{
		return JS_EXCEPTION;
	}
	for (const Rml::Element* Ancestor = ParentNode->Element.get(); Ancestor; Ancestor = Ancestor->GetParentNode())
	{
		if (Ancestor == ChildNode->Element.get())
		{
			return JS_ThrowTypeError(Context, "An element cannot contain itself");
		}
	}

	Rml::ElementPtr Element = std::move(ChildNode->Owned);
	if (!Element)
	{
		Rml::Element* OldParent = ChildNode->Element->GetParentNode();
		if (!OldParent)
		{
			return JS_ThrowTypeError(Context, "A removed element cannot be added again");
		}
		Element = OldParent->RemoveChild(ChildNode->Element.get());
	}
	ParentNode->Element->InsertBefore(std::move(Element), NextNode ? NextNode->Element.get() : nullptr);
	return JS_UNDEFINED;
}

JSValue FNativeWebUIScript::AddTimer(JSValueConst Callback, JSValueConst Delay, bool bRepeat)
{
	double Milliseconds = 0;
	if (!JS_IsFunction(Context, Callback))
	{
		return JS_ThrowTypeError(Context, "A timer needs a function");
	}
	if (!JS_IsUndefined(Delay) && JS_ToFloat64(Context, &Milliseconds, Delay))
	{
		return JS_EXCEPTION;
	}
	const double Seconds = Milliseconds > 0 ? Milliseconds / 1000 : 0;
	Timers.Add({ ++LastTimerId, FPlatformTime::Seconds() + Seconds, bRepeat ? Seconds : -1, JS_DupValue(Context, Callback) });
	return JS_NewInt32(Context, LastTimerId);
}

void FNativeWebUIScript::RemoveTimer(int32 Id)
{
	const int32 Index = Timers.IndexOfByPredicate([Id](const FTimer& Timer) { return Timer.Id == Id; });
	if (Index != INDEX_NONE)
	{
		const JSValue Callback = Timers[Index].Callback;
		Timers.RemoveAt(Index);
		JS_FreeValue(Context, Callback);
	}
}

void FNativeWebUIScript::Call(JSValueConst Function, int32 NumArguments, JSValueConst* Arguments)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Script.Call");
	FNativeWebUIRuntime::Get()->MarkChanged();
	Enter();
	const JSValue Result = JS_Call(Context, Function, JS_UNDEFINED, NumArguments, Arguments);
	Leave();
	Finish(Result);
}

void FNativeWebUIScript::Enter()
{
	if (Depth++ > 0)
	{
		return;
	}
	JS_UpdateStackTop(Runtime);
	const float Limit = GetDefault<UNativeWebUISettings>()->ScriptTimeLimit;
	Deadline = Limit > 0.f ? FPlatformTime::Seconds() + Limit : 0.0;
	bTimedOut = false;
}

void FNativeWebUIScript::Finish(JSValue Result)
{
	if (JS_IsException(Result))
	{
		LogException();
	}
	JS_FreeValue(Context, Result);
	if (Depth > 0)
	{
		return;
	}

	Enter();
	JSContext* JobContext = nullptr;
	while (const int Status = JS_ExecutePendingJob(Runtime, &JobContext))
	{
		if (Status < 0)
		{
			LogException();
		}
	}
	Leave();

	const TArray<TPair<JSValue, JSValue>> Unhandled = MoveTemp(Rejections);
	for (const TPair<JSValue, JSValue>& Rejection : Unhandled)
	{
		FNativeWebUIRuntime::Report(ELogVerbosity::Error, TEXT("Unhandled promise rejection: ") + ToText(Rejection.Value));
		JS_FreeValue(Context, Rejection.Key);
		JS_FreeValue(Context, Rejection.Value);
	}
}

FString FNativeWebUIScript::ToText(JSValueConst Value) const
{
	FString Text = FromRml(ToString(Value));
	if (JS_IsError(Value))
	{
		const JSValue Stack = JS_GetPropertyStr(Context, Value, "stack");
		Text += TEXT("\n") + FromRml(ToString(Stack));
		JS_FreeValue(Context, Stack);
	}
	return Text;
}

Rml::String FNativeWebUIScript::ToString(JSValueConst Value) const
{
	const char* Text = JS_ToCString(Context, Value);
	if (!Text)
	{
		// The value's own toString failed.
		JS_FreeValue(Context, JS_GetException(Context));
		return Rml::String();
	}
	const Rml::String Result = Text;
	JS_FreeCString(Context, Text);
	return Result;
}

void FNativeWebUIScript::LogException()
{
	const JSValue Exception = JS_GetException(Context);
	FString Text = ToText(Exception);
	if (bTimedOut && JS_IsUncatchableError(Exception))
	{
		Text = FString::Printf(TEXT("A script ran for longer than %g seconds and was stopped. An endless loop is the usual cause. The limit is "
			"Script Time Limit in Project Settings > Plugins > Native Web UI.\n%s"), GetDefault<UNativeWebUISettings>()->ScriptTimeLimit, *Text);
	}
	else if (Text.Contains(TEXT("out of memory")))
	{
		Text = FString::Printf(TEXT("The document's scripts tried to use more than %d MB. The limit is Script Memory Limit in Project Settings > "
			"Plugins > Native Web UI.\n%s"), GetDefault<UNativeWebUISettings>()->ScriptMemoryLimit, *Text);
	}
	FNativeWebUIRuntime::Report(ELogVerbosity::Error, Text);
	JS_FreeValue(Context, Exception);
}
