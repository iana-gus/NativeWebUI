// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIBinding.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "NativeWebUIRuntime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace
{
	TSharedPtr<FJsonValue>& GetSlot(void* Pointer) { return *static_cast<TSharedPtr<FJsonValue>*>(Pointer); }

	TArray<TSharedPtr<FJsonValue>>* GetArray(void* Pointer)
	{
		TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
		const TSharedPtr<FJsonValue>& Value = GetSlot(Pointer);
		return Value && Value->TryGetArray(Array) ? Array : nullptr;
	}
}

void FNativeWebUIBinding::SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)
{
	FEntry& Entry = Entries[ToRml(Name)];
	Entry.Value = Value;
	Entry.bChanged = true;
	Entry.ChangedAt = ++Revision;
}

TOptional<TArray<FString>> FNativeWebUIBinding::GetChangesSince(uint32 SeenRevision) const
{
	if (UnknownChangeAt > SeenRevision)
	{
		return {};
	}
	TArray<FString> Names;
	for (const auto& [Name, Entry] : Entries)
	{
		if (Entry.ChangedAt > SeenRevision)
		{
			Names.Add(FromRml(Name));
		}
	}
	return Names;
}

TArray<FString> FNativeWebUIBinding::GetNames() const
{
	TArray<FString> Names;
	for (const auto& [Name, Entry] : Entries)
	{
		if (Entry.Value)
		{
			Names.Add(FromRml(Name));
		}
	}
	return Names;
}

TSharedPtr<FJsonValue> FNativeWebUIBinding::GetValue(const FString& Name) const
{
	const auto Found = Entries.find(ToRml(Name));
	return Found != Entries.end() ? Found->second.Value : nullptr;
}

void FNativeWebUIBinding::Attach(Rml::Context& Context)
{
	// Missing variables are allowed so that values can be set after the document has loaded.
	Context.CreateDataModel(FNativeWebUIRuntime::DataModelName, nullptr, true);
	for (auto& [Name, Entry] : Entries)
	{
		Entry.bBound = false;
		Entry.bChanged = true;
	}
	Flush(Context);
}

void FNativeWebUIBinding::Flush(Rml::Context& Context)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.DataBinding");
	for (auto& [Name, Entry] : Entries)
	{
		if (Entry.bChanged)
		{
			Entry.bChanged = false;
			Rml::DataModelConstructor Model = Context.GetDataModel(FNativeWebUIRuntime::DataModelName);
			Entry.bBound = Entry.bBound || Model.BindCustomDataVariable(Name, Rml::DataVariable(this, &Entry.Value));
			if (Entry.bBound)
			{
				Model.GetModelHandle().DirtyVariable(Name);
			}
		}
	}
}

bool FNativeWebUIBinding::Get(void* Pointer, Rml::Variant& OutValue)
{
	const TSharedPtr<FJsonValue>& Value = GetSlot(Pointer);
	if (!Value)
	{
		return false;
	}
	switch (Value->Type)
	{
	case EJson::Boolean:
		OutValue = Value->AsBool();
		return true;
	case EJson::Number:
		OutValue = Value->AsNumber();
		return true;
	case EJson::String:
		OutValue = ToRml(Value->AsString());
		return true;
	default:
		return false;
	}
}

bool FNativeWebUIBinding::Set(void* Pointer, const Rml::Variant& NewValue)
{
	TSharedPtr<FJsonValue>& Value = GetSlot(Pointer);
	++Revision;
	// A field may write to a whole value or to part of one.
	FEntry* Changed = nullptr;
	for (auto& [Name, Entry] : Entries)
	{
		Changed = &Entry.Value == Pointer ? &Entry : Changed;
	}
	(Changed ? Changed->ChangedAt : UnknownChangeAt) = Revision;
	switch (NewValue.GetType())
	{
	case Rml::Variant::BOOL:
		Value = MakeShared<FJsonValueBoolean>(NewValue.Get<bool>());
		break;
	case Rml::Variant::FLOAT:
	case Rml::Variant::DOUBLE:
	case Rml::Variant::INT:
	case Rml::Variant::INT64:
		Value = MakeShared<FJsonValueNumber>(NewValue.Get<double>());
		break;
	default:
		Value = MakeShared<FJsonValueString>(FromRml(NewValue.Get<Rml::String>()));
	}
	return true;
}

int FNativeWebUIBinding::Size(void* Pointer)
{
	TArray<TSharedPtr<FJsonValue>>* Array = GetArray(Pointer);
	return Array ? Array->Num() : 0;
}

Rml::DataVariable FNativeWebUIBinding::Child(void* Pointer, const Rml::DataAddressEntry& Address)
{
	if (TArray<TSharedPtr<FJsonValue>>* Array = GetArray(Pointer))
	{
		if (Address.name == "size")
		{
			return Rml::MakeLiteralIntVariable(Array->Num());
		}
		return Array->IsValidIndex(Address.index)
			? Rml::DataVariable(this, &(*Array)[Address.index]) : Rml::DataVariable();
	}

	const TSharedPtr<FJsonObject>* Object = nullptr;
	const TSharedPtr<FJsonValue>& Value = GetSlot(Pointer);
	if (Value && Value->TryGetObject(Object))
	{
		// Blueprint struct members may contain spaces, which markup cannot, and JSON conversion changes their case.
		const FString Name = FromRml(Address.name);
		for (auto& Field : (*Object)->Values)
		{
			if (FString(*Field.Key).Replace(TEXT(" "), TEXT("")).Equals(Name, ESearchCase::IgnoreCase))
			{
				return Rml::DataVariable(this, &Field.Value);
			}
		}
	}
	return Rml::DataVariable();
}
