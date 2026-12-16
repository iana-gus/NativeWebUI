// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIData.h"

#include "NativeWebUIBinding.h"

FNativeWebUIData::FNativeWebUIData() : Binding(MakeUnique<FNativeWebUIBinding>()) {}

FNativeWebUIData::~FNativeWebUIData() = default;

void FNativeWebUIData::SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)
{
	Binding->SetValue(Name, Value);
}

TSharedPtr<FJsonValue> FNativeWebUIData::GetValue(const FString& Name) const
{
	return Binding->GetValue(Name);
}

FNativeWebUIBinding& FNativeWebUIData::GetBinding() const
{
	return *Binding;
}
