// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "Components/Widget.h"
#include "CoreMinimal.h"
#include "NativeWebUIEvents.h"

#include "NativeWebUIWidget.generated.h"

class FJsonValue;
class FNativeWebUIData;
class SNativeWebUI;
class UNativeWebUIInputConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNativeWebUIElementClickedEvent, const FString&, ElementId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FNativeWebUIElementFocusedEvent, const FString&, ElementId, ENativeWebUIFocusCause, Cause);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FNativeWebUIElementAdjustedEvent, const FString&, ElementId, ENativeWebUIAdjustDirection, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNativeWebUIScriptEvent, const FString&, EventName);

/** UMG widget that displays a markup document. Give it a size through its slot; it has no intrinsic size. */
UCLASS(meta = (DisplayName = "Native Web UI"))
class NATIVEWEBUI_API UNativeWebUIWidget : public UWidget
{
	GENERATED_BODY()

public:
	/** Document shown when the widget is created, such as "/Game/UI/Hud.rml" or "UI/Hud.rml". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Native Web UI", meta = (GetOptions = "GetDocumentOptions"))
	FString DocumentPath;

	/**
	 * Keys and buttons for this document while it has focus, instead of the asset in Project Settings > Plugins > Native Web UI.
	 * Empty uses that one, or Unreal's defaults.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Native Web UI")
	TObjectPtr<UNativeWebUIInputConfig> Input;

	/** Called with the id of the clicked element, or of its nearest ancestor that has one. */
	UPROPERTY(BlueprintAssignable, Category = "Native Web UI")
	FNativeWebUIElementClickedEvent OnElementClicked;

	/**
	 * Called when the selection moves to an element, or the mouse moves onto one, with the id of the element or of its nearest
	 * ancestor that has one, and why: navigation, the mouse, a script, or the document selecting it as it loads. Only elements that
	 * the selection can reach count, such as buttons and form fields. Runs at the widget's next tick.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Native Web UI")
	FNativeWebUIElementFocusedEvent OnElementFocused;

	/**
	 * Called when left or right is pressed on a selected element styled nav-adjust: horizontal, with the id of the element or of its
	 * nearest ancestor that has one. The selection stays, so the game can change the setting the element shows. The arrow keys, the
	 * D-pad and the stick; held, they repeat as navigation does. Text fields and sliders keep their keys.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Native Web UI")
	FNativeWebUIElementAdjustedEvent OnElementAdjusted;

	/** Called when a React component uses sendEvent. If it sent a value too, read it with Get UI Value and the event's name. */
	UPROPERTY(BlueprintAssignable, Category = "Native Web UI", meta = (DisplayName = "On UI Event"))
	FNativeWebUIScriptEvent OnUIEvent;

	/** Shows another document. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool LoadDocument(const FString& Path);

	/**
	 * Sets a value that markup can show, such as {{health}}. Arrays work with data-for, and form fields with data-value can
	 * change it. Names are case-sensitive. Works before the widget is on screen.
	 */
	void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value);

	/** Returns null if no value has that name. */
	TSharedPtr<FJsonValue> GetValue(const FString& Name) const;

	/** Replaces an element's contents with plain text. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementText(const FString& ElementId, const FText& Text);

	/** Adds or removes a style class. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled);

	/** Sets an inline style property, such as "width" to "50%". */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value);

	/** Sets a scalar parameter of the material that the element's "decorator: material(...)" draws. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementMaterialParameter(const FString& ElementId, const FString& Parameter, float Value);

	/** Sets a vector parameter of the material that the element's "decorator: material(...)" draws. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementMaterialColor(const FString& ElementId, const FString& Parameter, FLinearColor Value);

	/**
	 * Sends an event to the document, for example when the player presses a button that the document should know about. It goes
	 * to the selected element and up through its ancestors, to the innermost script listener: "nextTab" calls onNextTab in React.
	 * Names are not case-sensitive. To send a value too, set it with Set UI Value first. Returns true if a script received it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI", meta = (DisplayName = "Send UI Event"))
	bool SendEvent(const FString& Name);

	/** Changes the keys and buttons for this document. Null uses the asset in Project Settings. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI", meta = (DisplayName = "Set UI Input"))
	void SetInputConfig(UNativeWebUIInputConfig* Config);

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	/**
	 * Sets a value that markup can show, such as {{health}}.
	 * @param Name Case-sensitive name used in the markup.
	 * @param Value A number, text, boolean, structure, or an array of them for data-for lists.
	 */
	UFUNCTION(BlueprintCallable, CustomThunk, Category = "Native Web UI", meta = (DisplayName = "Set UI Value", CustomStructureParam = "Value"))
	void K2_SetValue(const FString& Name, const int32& Value);
	DECLARE_FUNCTION(execK2_SetValue);

	/** Reads a value, such as what the player typed into a field with data-value. Returns false if it does not exist or has another type. */
	UFUNCTION(BlueprintPure, CustomThunk, Category = "Native Web UI", meta = (DisplayName = "Get UI Value", CustomStructureParam = "Value"))
	bool K2_GetValue(const FString& Name, int32& Value) const;
	DECLARE_FUNCTION(execK2_GetValue);

#if WITH_EDITOR
	/** Lists the markup files of the project and its plugins. */
	UFUNCTION()
	static TArray<FString> GetDocumentOptions();
#endif

	TSharedPtr<SNativeWebUI> Slate;
	TSharedPtr<FNativeWebUIData> Data;
};
