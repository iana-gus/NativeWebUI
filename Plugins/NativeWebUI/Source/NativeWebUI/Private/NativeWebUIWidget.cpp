// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIWidget.h"

#include "Dom/JsonValue.h"
#include "JsonObjectConverter.h"
#include "NativeWebUIData.h"
#include "NativeWebUIInputConfig.h"
#include "NativeWebUIRuntime.h"
#include "SNativeWebUI.h"

#if WITH_EDITOR
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#endif

#define LOCTEXT_NAMESPACE "NativeWebUI"

bool UNativeWebUIWidget::LoadDocument(const FString& Path)
{
	DocumentPath = Path;
	const TGuardValue<bool> Guard(FNativeWebUIRuntime::bIsLoadingPreview, IsDesignTime());
	return Slate && Slate->LoadDocument(Path);
}

void UNativeWebUIWidget::SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)
{
	if (!Data)
	{
		Data = MakeShared<FNativeWebUIData>();
	}
	Data->SetValue(Name, Value);
}

TSharedPtr<FJsonValue> UNativeWebUIWidget::GetValue(const FString& Name) const
{
	return Data ? Data->GetValue(Name) : nullptr;
}

DEFINE_FUNCTION(UNativeWebUIWidget::execK2_SetValue)
{
	P_GET_PROPERTY(FStrProperty, Name);
	Stack.MostRecentProperty = nullptr;
	Stack.MostRecentPropertyAddress = nullptr;
	Stack.StepCompiledIn<FProperty>(nullptr);
	FProperty* Property = Stack.MostRecentProperty;
	const void* Address = Stack.MostRecentPropertyAddress;
	P_FINISH;

	P_NATIVE_BEGIN;
	if (Property && Address)
	{
		P_THIS->SetValue(Name, FJsonObjectConverter::UPropertyToJsonValue(Property, Address));
	}
	else
	{
		FFrame::KismetExecutionMessage(TEXT("Set UI Value could not read its value. Store it in a variable first."), ELogVerbosity::Warning);
	}
	P_NATIVE_END;
}

DEFINE_FUNCTION(UNativeWebUIWidget::execK2_GetValue)
{
	P_GET_PROPERTY(FStrProperty, Name);
	Stack.MostRecentProperty = nullptr;
	Stack.MostRecentPropertyAddress = nullptr;
	Stack.StepCompiledIn<FProperty>(nullptr);
	FProperty* Property = Stack.MostRecentProperty;
	void* Address = Stack.MostRecentPropertyAddress;
	P_FINISH;

	P_NATIVE_BEGIN;
	const TSharedPtr<FJsonValue> Value = P_THIS->GetValue(Name);
	*static_cast<bool*>(RESULT_PARAM) = Value && Property && Address && FJsonObjectConverter::JsonValueToUProperty(Value, Property, Address);
	P_NATIVE_END;
}

bool UNativeWebUIWidget::SetElementText(const FString& ElementId, const FText& Text)
{
	return Slate && Slate->SetElementText(ElementId, Text);
}

bool UNativeWebUIWidget::SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled)
{
	return Slate && Slate->SetElementClass(ElementId, ClassName, bEnabled);
}

bool UNativeWebUIWidget::SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value)
{
	return Slate && Slate->SetElementStyle(ElementId, Property, Value);
}

bool UNativeWebUIWidget::SetElementMaterialParameter(const FString& ElementId, const FString& Parameter, float Value)
{
	return Slate && Slate->SetElementMaterialParameter(ElementId, Parameter, Value);
}

bool UNativeWebUIWidget::SetElementMaterialColor(const FString& ElementId, const FString& Parameter, FLinearColor Value)
{
	return Slate && Slate->SetElementMaterialColor(ElementId, Parameter, Value);
}

bool UNativeWebUIWidget::SendEvent(const FString& Name)
{
	return Slate && Slate->SendEvent(Name);
}

void UNativeWebUIWidget::SetInputConfig(UNativeWebUIInputConfig* Config)
{
	Input = Config;
	if (Slate)
	{
		Slate->SetInputConfig(Config);
	}
}

void UNativeWebUIWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

#if WITH_EDITOR
const FText UNativeWebUIWidget::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Native Web UI");
}

void UNativeWebUIWidget::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (Slate && Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UNativeWebUIWidget, Input))
	{
		Slate->SetInputConfig(Input);
	}
	if (Slate && Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UNativeWebUIWidget, DocumentPath))
	{
		// Show nothing, rather than the previous document, if there is no new one.
		Slate->LoadMarkup(TEXT("<rml><body/></rml>"));
		if (!DocumentPath.IsEmpty())
		{
			LoadDocument(DocumentPath);
		}
	}
}

TArray<FString> UNativeWebUIWidget::GetDocumentOptions()
{
	TArray<FString> Options;
	const auto AddFiles = [&Options](const FString& MountPath, const FString& Directory) {
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *Directory, TEXT("*.rml"), true, false);
		for (FString& File : Files)
		{
			FPaths::MakePathRelativeTo(File, *(Directory / TEXT("")));
			Options.Add(MountPath / File);
		}
	};
	AddFiles(TEXT("/Game"), FPaths::ProjectContentDir());
	for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPluginsWithContent())
	{
		if (Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project)
		{
			AddFiles(Plugin->GetMountedAssetPath(), Plugin->GetContentDir());
		}
	}
	Options.Sort();
	return Options;
}
#endif

TSharedRef<SWidget> UNativeWebUIWidget::RebuildWidget()
{
	if (!Data)
	{
		Data = MakeShared<FNativeWebUIData>();
	}
	const TGuardValue<bool> Guard(FNativeWebUIRuntime::bIsLoadingPreview, IsDesignTime());
	Slate = SNew(SNativeWebUI)
		.Data(Data)
		.DocumentPath(DocumentPath)
		.OnElementClicked_Lambda([WeakThis = TWeakObjectPtr<UNativeWebUIWidget>(this)](const FString& ElementId) {
			if (UNativeWebUIWidget* This = WeakThis.Get())
			{
				This->OnElementClicked.Broadcast(ElementId);
			}
		})
		.OnElementFocused_Lambda([WeakThis = TWeakObjectPtr<UNativeWebUIWidget>(this)](const FString& ElementId, ENativeWebUIFocusCause Cause) {
			if (UNativeWebUIWidget* This = WeakThis.Get())
			{
				This->OnElementFocused.Broadcast(ElementId, Cause);
			}
		})
		.OnElementAdjusted_Lambda([WeakThis = TWeakObjectPtr<UNativeWebUIWidget>(this)](const FString& ElementId, ENativeWebUIAdjustDirection Direction) {
			if (UNativeWebUIWidget* This = WeakThis.Get())
			{
				This->OnElementAdjusted.Broadcast(ElementId, Direction);
			}
		})
		.OnUIEvent_Lambda([WeakThis = TWeakObjectPtr<UNativeWebUIWidget>(this)](const FString& EventName) {
			if (UNativeWebUIWidget* This = WeakThis.Get())
			{
				This->OnUIEvent.Broadcast(EventName);
			}
		});
	Slate->SetInputConfig(Input);
	return Slate.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
