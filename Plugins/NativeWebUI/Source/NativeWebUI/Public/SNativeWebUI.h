// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "NativeWebUIEvents.h"
#include "Widgets/SLeafWidget.h"

class FJsonValue;
class FNativeWebUIData;
class UNativeWebUIInputConfig;

DECLARE_DELEGATE_OneParam(FOnNativeWebUIElementClicked, const FString& /*ElementId*/);
DECLARE_DELEGATE_TwoParams(FOnNativeWebUIElementFocused, const FString& /*ElementId*/, ENativeWebUIFocusCause /*Cause*/);
DECLARE_DELEGATE_TwoParams(FOnNativeWebUIElementAdjusted, const FString& /*ElementId*/, ENativeWebUIAdjustDirection /*Direction*/);
DECLARE_DELEGATE_OneParam(FOnNativeWebUIEvent, const FString& /*EventName*/);

/** Slate widget that lays out and draws one markup document. */
class NATIVEWEBUI_API SNativeWebUI : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SNativeWebUI) {}
		/** Document to load. "/Game/UI/Hud.rml" and "/PluginName/Hud.rml" use mount points; "UI/Hud.rml" is relative to Content. */
		SLATE_ARGUMENT(FString, DocumentPath)
		/** Called with the id of the clicked element, or of its nearest ancestor that has one. */
		SLATE_EVENT(FOnNativeWebUIElementClicked, OnElementClicked)
		/**
		 * Called at the next tick when the selection moves to an element, or the mouse moves onto one, with the id of the element or
		 * of its nearest ancestor that has one, and the reason. Only elements that the selection can reach count: those with
		 * tab-index: auto, as Base.rcss gives buttons and form fields. Content moving under a resting mouse, and a hidden cursor, do
		 * not count.
		 */
		SLATE_EVENT(FOnNativeWebUIElementFocused, OnElementFocused)
		/**
		 * Called when left or right is pressed on a selected element styled nav-adjust: horizontal, which then keeps the selection, with
		 * the id of the element or of its nearest ancestor that has one. The arrow keys, the D-pad and the stick; held, they repeat as
		 * navigation does. Text fields and sliders keep their keys.
		 */
		SLATE_EVENT(FOnNativeWebUIElementAdjusted, OnElementAdjusted)
		/** Called when a script sends an event. If it sent a value too, GetValue with the event's name returns it. */
		SLATE_EVENT(FOnNativeWebUIEvent, OnUIEvent)
		/** Optional. Values kept by the owner of this widget, so that they survive when it is created again. See NativeWebUIData.h. */
		SLATE_ARGUMENT(TSharedPtr<FNativeWebUIData>, Data)
	SLATE_END_ARGS()

	SNativeWebUI();
	virtual ~SNativeWebUI() override;
	void Construct(const FArguments& InArgs);

	/** Replaces the current document. Returns false and logs the reason if it cannot be loaded. */
	bool LoadDocument(const FString& Path);
	bool LoadMarkup(const FString& Markup);

	/** Sets a value that markup can show, such as {{health}}. Arrays work with data-for. Form fields can change it. */
	void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value);

	/** Returns null if no value has that name. */
	TSharedPtr<FJsonValue> GetValue(const FString& Name) const;

	/**
	 * Change an element of the current document. Return false if no element has that id. If the markup contains NSLOCTEXT, changing the
	 * language loads the document again, which undoes these changes.
	 */
	bool SetElementText(const FString& ElementId, const FText& Text);
	bool SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled);
	bool SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value);
	/**
	 * Set a parameter of the material that the element's "decorator: material(...)" draws, as its material-<parameter> attribute
	 * does. Colours are linear, as in the material.
	 */
	bool SetElementMaterialParameter(const FString& ElementId, const FString& Parameter, float Value);
	bool SetElementMaterialColor(const FString& ElementId, const FString& Parameter, const FLinearColor& Value);

	/** Returns an element's contents as markup, or an empty string if it does not exist. */
	FString GetElementMarkup(const FString& ElementId) const;

	/** Returns an element's border box in physical pixels relative to this widget, or an unset value if it does not exist. */
	TOptional<FBox2f> GetElementBounds(const FString& ElementId) const;

	/**
	 * Sends an event to the selected element, or to the document if nothing is selected. It travels up through the element's
	 * ancestors to the innermost script listener: "nextTab" calls onNextTab in React. Names are not case-sensitive. Returns true if
	 * a script received it.
	 */
	bool SendEvent(const FString& Name);

	/**
	 * Keys and buttons for this document while it has focus. Null uses the asset in Project Settings > Plugins > Native Web UI,
	 * or Unreal's defaults. See NativeWebUIInputConfig.h.
	 */
	void SetInputConfig(const UNativeWebUIInputConfig* Config);

#if WITH_EDITOR
	/** Makes every widget load its document again at its next tick. Values set by the game are kept; scripts start over. */
	static void ReloadDocuments();
#endif

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseLeave(const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FNavigationReply OnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyChar(const FGeometry& Geometry, const FCharacterEvent& Event) override;
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;

private:
	class FView;
	TUniquePtr<FView> View;
};
