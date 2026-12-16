// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "NativeWebUIData.h"
#include "RmlUiIncludes.h"

#include <map>

class FJsonValue;

/**
 * The values of an FNativeWebUIData, which keeps RmlUi out of its public header. Exposes JSON values to RmlUi's data binding.
 * Changes are tracked once, not for each context, so only one context at a time receives them.
 */
class FNativeWebUIBinding final : private Rml::VariableDefinition
{
public:
	FNativeWebUIBinding() : VariableDefinition(Rml::DataVariableType::Scalar) {}

	void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value);
	TSharedPtr<FJsonValue> GetValue(const FString& Name) const;

	/** The names of every value, for the inspector. */
	TArray<FString> GetNames() const;

	/** Changes whenever any value does. */
	uint32 GetRevision() const { return Revision; }

	/**
	 * The names of the values that changed after a revision. Unset if any value may have changed, as when a form field changes part
	 * of a structure.
	 */
	TOptional<TArray<FString>> GetChangesSince(uint32 SeenRevision) const;

	/** Events sent by scripts, with an optional value each. The widget delivers them when no script is running. */
	TArray<TPair<FString, TSharedPtr<FJsonValue>>> PendingEvents;

	/** Starts supplying a context. Call before it loads a document. */
	void Attach(Rml::Context& Context);

	/** Tells the attached context about values set since the last call. */
	void Flush(Rml::Context& Context);

private:
	struct FEntry
	{
		TSharedPtr<FJsonValue> Value;
		bool bBound = false;
		bool bChanged = false;
		/** The revision of its last change. */
		uint32 ChangedAt = 0;
	};

	// Each pointer is a TSharedPtr<FJsonValue>*, either in an entry or inside its value.
	virtual bool Get(void* Pointer, Rml::Variant& OutValue) override;
	virtual bool Set(void* Pointer, const Rml::Variant& NewValue) override;
	virtual int Size(void* Pointer) override;
	virtual Rml::DataVariable Child(void* Pointer, const Rml::DataAddressEntry& Address) override;

	/** RmlUi keeps pointers to entries, and its names are case-sensitive; TMap offers neither. */
	std::map<Rml::String, FEntry> Entries;
	uint32 Revision = 0;
	/** The last revision at which a change could not be traced to one value. */
	uint32 UnknownChangeAt = 0;
};
