// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/ITextInputMethodSystem.h"
#include "Layout/Geometry.h"
#include "NativeWebUIRuntime.h"
#include "Widgets/Input/IVirtualKeyboardEntry.h"

class SWidget;

/**
 * Lets the player type into one view's text fields with an input method editor (IME), as Chinese, Japanese and Korean need, and
 * with the on-screen keyboard of consoles, phones and tablets.
 */
class FNativeWebUITextInput final : public ITextInputMethodContext, public Rml::TextInputHandler, public TSharedFromThis<FNativeWebUITextInput>
{
public:
	explicit FNativeWebUITextInput(FNativeWebUIOutput& InOutput)
		: Output(InOutput)
	{
	}

	void SetContext(Rml::Context* InContext) { Context = InContext; }

	/** Starts or stops the input method as needed, and reports changes to it. Call every frame. */
	void Update(const TSharedRef<SWidget>& InWidget, const FGeometry& InGeometry);

	/** Call when the widget loses the keyboard. Text that is being composed stays as it is. */
	void Stop();

	/** Call before the view is destroyed. */
	void Unregister();

	/** True on platforms that show an on-screen keyboard for text fields, or when NativeWebUI.VirtualKeyboard is 1. */
	static bool NeedsVirtualKeyboard();

	/**
	 * Shows the on-screen keyboard for the focused text field, if there is one and the platform needs it. Call when the player clicks or
	 * touches a text field, or presses the accept button on it. Returns true if the keyboard was asked for.
	 */
	bool ShowVirtualKeyboard(int32 UserIndex);
	void HideVirtualKeyboard();
	bool IsVirtualKeyboardShown() const { return bKeyboardShown; }

	/** What the platform's on-screen keyboard reads and changes. */
	TSharedRef<IVirtualKeyboardEntry> GetVirtualKeyboardEntry();

	/** For tests: replaces showing and hiding the platform's keyboard, which does nothing on Windows. */
	static inline TFunction<void(bool bShow, TSharedPtr<IVirtualKeyboardEntry> Entry)> ShowVirtualKeyboardForTests;

	virtual void OnActivate(Rml::TextInputContext* InField) override;
	virtual void OnDeactivate(Rml::TextInputContext* InField) override;
	virtual void OnDestroy(Rml::TextInputContext* InField) override;

	// Positions are in UTF-16 units here, but in whole characters in RmlUi.
	virtual bool IsComposing() override { return bIsComposing; }
	virtual bool IsReadOnly() override { return !Field; }
	virtual uint32 GetTextLength() override { return GetText().Len(); }
	virtual void GetSelectionRange(uint32& OutBegin, uint32& OutLength, ECaretPosition& OutCaret) override;
	virtual void SetSelectionRange(const uint32 Begin, const uint32 Length, const ECaretPosition Caret) override;
	virtual void GetTextInRange(const uint32 Begin, const uint32 Length, FString& OutText) override { OutText = GetText().Mid(Begin, Length); }
	virtual void SetTextInRange(const uint32 Begin, const uint32 Length, const FString& Text) override;
	virtual int32 GetCharacterIndexFromPoint(const FVector2D&) override { return INDEX_NONE; }
	virtual bool GetTextBounds(const uint32 Begin, const uint32 Length, FVector2D& OutPosition, FVector2D& OutSize) override;
	virtual void GetScreenBounds(FVector2D& OutPosition, FVector2D& OutSize) override;
	virtual TSharedPtr<FGenericWindow> GetWindow() override;
	virtual void BeginComposition() override { bIsComposing = true; }
	virtual void UpdateCompositionRange(const int32 Begin, const uint32 Length) override;
	virtual void EndComposition() override;

private:
	class FKeyboardEntry;

	/** Gives the focused field text from the on-screen keyboard, which may arrive on another thread. */
	void ApplyKeyboardText();

	FString GetText() const;
	void ShowComposition();

	/** Remembers what the input method knows, so that only other changes are reported to it. */
	void Remember();

	FNativeWebUIOutput& Output;
	Rml::Context* Context = nullptr;

	/** The focused text field. Null if there is none. */
	Rml::TextInputContext* Field = nullptr;

	TWeakPtr<SWidget> Widget;
	FGeometry Geometry;
	TSharedPtr<ITextInputMethodChangeNotifier> Notifier;
	bool bIsRegistered = false;
	bool bIsActive = false;
	bool bIsComposing = false;
	int32 CompositionBegin = 0;
	int32 CompositionLength = 0;

	FString KnownText;
	FIntPoint KnownSelection = FIntPoint::ZeroValue;
	FBox2f KnownCaret = FBox2f(ForceInit);

	TSharedPtr<FKeyboardEntry> Keyboard;
	bool bKeyboardShown = false;
	int32 KeyboardUser = 0;
};
