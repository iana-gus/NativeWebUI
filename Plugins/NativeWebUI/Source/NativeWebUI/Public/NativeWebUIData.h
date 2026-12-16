// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"

class FJsonValue;
class FNativeWebUIBinding;

/**
 * Named values that documents show, such as {{health}}. Pass one to SNativeWebUI so that values can be set before the widget
 * exists and survive when it is created again. UNativeWebUIWidget keeps one of its own. Give it to one widget at a time: when two
 * widgets show it together, only one of them updates.
 */
class NATIVEWEBUI_API FNativeWebUIData final : public FNoncopyable
{
public:
	FNativeWebUIData();
	~FNativeWebUIData();

	/** Sets a value. Arrays work with data-for. Documents that show it update on the widget's next tick. */
	void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value);

	/** Returns null if no value has that name. */
	TSharedPtr<FJsonValue> GetValue(const FString& Name) const;

	/** For the plugin's own use. */
	FNativeWebUIBinding& GetBinding() const;

private:
	TUniquePtr<FNativeWebUIBinding> Binding;
};
