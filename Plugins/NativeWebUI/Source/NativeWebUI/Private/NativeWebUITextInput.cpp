// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUITextInput.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/ScopeLock.h"
#include "Widgets/SWindow.h"

namespace
{
	ITextInputMethodSystem* GetSystem()
	{
		return FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetTextInputMethodSystem() : nullptr;
	}

	bool IsPairStart(const FString& Text, int32 Index)
	{
		return Index + 1 < Text.Len() && StringConv::IsHighSurrogate(Text[Index]) && StringConv::IsLowSurrogate(Text[Index + 1]);
	}

	int32 ToCharacters(const FString& Text, int32 Units)
	{
		int32 Characters = 0;
		for (int32 Index = 0; Index < FMath::Min(Units, Text.Len()); Index += IsPairStart(Text, Index) ? 2 : 1)
		{
			++Characters;
		}
		return Characters;
	}

	int32 ToUnits(const FString& Text, int32 Characters)
	{
		int32 Index = 0;
		for (; Characters > 0 && Index < Text.Len(); --Characters)
		{
			Index += IsPairStart(Text, Index) ? 2 : 1;
		}
		return Index;
	}

	TAutoConsoleVariable<int32> CVarVirtualKeyboard(TEXT("NativeWebUI.VirtualKeyboard"), 0,
		TEXT("1 asks for the on-screen keyboard when a text field is clicked or accepted, even on platforms that do not need one, to test it. ")
		TEXT("0 asks only where the platform needs it, as on consoles, phones and tablets."));
}

/**
 * What the platform's on-screen keyboard reads and changes. Platforms may call it from another thread, so it only touches a copy of the
 * field's state, and text it sets is applied on the game thread.
 */
class FNativeWebUITextInput::FKeyboardEntry final : public IVirtualKeyboardEntry
{
public:
	virtual void SetTextFromVirtualKeyboard(const FText& NewText, ETextEntryType EntryType) override
	{
		if (EntryType == ETextEntryType::TextEntryCanceled)
		{
			return;
		}
		FScopeLock Lock(&Mutex);
		PendingText = NewText.ToString();
		bPendingAccepted |= EntryType == ETextEntryType::TextEntryAccepted;
	}

	virtual void SetSelectionFromVirtualKeyboard(int Begin, int End) override
	{
		FScopeLock Lock(&Mutex);
		PendingSelection = FIntPoint(FMath::Min(Begin, End), FMath::Max(Begin, End));
	}

	virtual FText GetText() const override
	{
		FScopeLock Lock(&Mutex);
		return FText::FromString(PendingText.Get(Text));
	}

	virtual bool GetSelection(int& OutBegin, int& OutEnd) override
	{
		FScopeLock Lock(&Mutex);
		OutBegin = Selection.X;
		OutEnd = Selection.Y;
		return true;
	}

	virtual FText GetHintText() const override
	{
		FScopeLock Lock(&Mutex);
		return FText::FromString(Hint);
	}

	virtual EKeyboardType GetVirtualKeyboardType() const override
	{
		FScopeLock Lock(&Mutex);
		return Type;
	}

	virtual FVirtualKeyboardOptions GetVirtualKeyboardOptions() const override { return FVirtualKeyboardOptions(); }

	virtual bool IsMultilineEntry() const override
	{
		FScopeLock Lock(&Mutex);
		return bMultiline;
	}

	/** Copies the field's state for the keyboard. Game thread. */
	void Read(const Rml::Element& Field, const FString& InText, FIntPoint InSelection)
	{
		FScopeLock Lock(&Mutex);
		Text = InText;
		Selection = InSelection;
		Hint = FromRml(Field.GetAttribute<Rml::String>("placeholder", ""));
		bMultiline = Field.GetTagName() == "textarea";
		// As in HTML, the type and inputmode attributes choose the keys.
		const Rml::String InputMode = Field.GetAttribute<Rml::String>("inputmode", "");
		Type = Field.GetAttribute<Rml::String>("type", "") == "password" ? Keyboard_Password
			: InputMode == "numeric" || InputMode == "decimal" || InputMode == "tel" ? Keyboard_Number
			: InputMode == "email" ? Keyboard_Email
			: InputMode == "url" ? Keyboard_Web
			: Keyboard_Default;
	}

	/** Text the keyboard set since the last call, and whether the player accepted it. Game thread. */
	TOptional<FString> TakeText(bool& bOutAccepted, TOptional<FIntPoint>& OutSelection)
	{
		FScopeLock Lock(&Mutex);
		bOutAccepted = bPendingAccepted;
		bPendingAccepted = false;
		OutSelection = PendingSelection;
		PendingSelection.Reset();
		TOptional<FString> Result = MoveTemp(PendingText);
		PendingText.Reset();
		return Result;
	}

private:
	mutable FCriticalSection Mutex;
	FString Text;
	FIntPoint Selection = FIntPoint::ZeroValue;
	FString Hint;
	EKeyboardType Type = Keyboard_Default;
	bool bMultiline = false;
	TOptional<FString> PendingText;
	TOptional<FIntPoint> PendingSelection;
	bool bPendingAccepted = false;
};

bool FNativeWebUITextInput::NeedsVirtualKeyboard()
{
	return FPlatformApplicationMisc::RequiresVirtualKeyboard() || CVarVirtualKeyboard.GetValueOnGameThread() != 0;
}

TSharedRef<IVirtualKeyboardEntry> FNativeWebUITextInput::GetVirtualKeyboardEntry()
{
	if (!Keyboard)
	{
		Keyboard = MakeShared<FKeyboardEntry>();
	}
	return Keyboard.ToSharedRef();
}

bool FNativeWebUITextInput::ShowVirtualKeyboard(int32 UserIndex)
{
	const Rml::Element* Focused = Field && Context ? Context->GetFocusElement() : nullptr;
	if (!Focused || !NeedsVirtualKeyboard() || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	GetVirtualKeyboardEntry();
	uint32 Begin = 0;
	uint32 Length = 0;
	ECaretPosition Caret;
	GetSelectionRange(Begin, Length, Caret);
	Keyboard->Read(*Focused, GetText(), FIntPoint(Begin, Begin + Length));
	bKeyboardShown = true;
	KeyboardUser = UserIndex;
	if (ShowVirtualKeyboardForTests)
	{
		ShowVirtualKeyboardForTests(true, Keyboard);
	}
	else
	{
		FSlateApplication::Get().ShowVirtualKeyboard(true, UserIndex, Keyboard);
	}
	return true;
}

void FNativeWebUITextInput::HideVirtualKeyboard()
{
	if (bKeyboardShown && ShowVirtualKeyboardForTests)
	{
		ShowVirtualKeyboardForTests(false, nullptr);
	}
	else if (bKeyboardShown && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().ShowVirtualKeyboard(false, KeyboardUser);
	}
	bKeyboardShown = false;
}

void FNativeWebUITextInput::ApplyKeyboardText()
{
	if (!Keyboard)
	{
		return;
	}
	bool bAccepted = false;
	TOptional<FIntPoint> Selection;
	const TOptional<FString> NewText = Keyboard->TakeText(bAccepted, Selection);
	if (!Field || !Context)
	{
		return;
	}
	if (NewText && !NewText->Equals(GetText(), ESearchCase::CaseSensitive))
	{
		// Replaces the whole text as typing would, so that the field's length limit applies and scripts and the game see the change.
		SetTextInRange(0, GetText().Len(), *NewText);
	}
	if (Selection && Field)
	{
		SetSelectionRange(Selection->X, Selection->Y - Selection->X, ECaretPosition::Ending);
	}
	// Accepting a single line is pressing Enter, as the keyboard's Done or Go key does in a browser.
	if (bAccepted && Field && Context->GetFocusElement() && Context->GetFocusElement()->GetTagName() != "textarea")
	{
		const TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
		Output.bChanged = true;
		Context->ProcessKeyDown(Rml::Input::KI_RETURN, 0);
		Context->ProcessKeyUp(Rml::Input::KI_RETURN, 0);
	}
	if (Field && Context->GetFocusElement())
	{
		uint32 Begin = 0;
		uint32 Length = 0;
		ECaretPosition Caret;
		GetSelectionRange(Begin, Length, Caret);
		Keyboard->Read(*Context->GetFocusElement(), GetText(), FIntPoint(Begin, Begin + Length));
	}
}

void FNativeWebUITextInput::Update(const TSharedRef<SWidget>& InWidget, const FGeometry& InGeometry)
{
	Widget = InWidget;
	Geometry = InGeometry;
	ApplyKeyboardText();
	const Rml::Element* Focused = Field ? Context->GetFocusElement() : nullptr;
	ITextInputMethodSystem* System = GetSystem();
	if (!System || !Focused || !InWidget->HasKeyboardFocus() || Focused->GetAttribute<Rml::String>("type", "") == "password")
	{
		Stop();
		return;
	}

	if (!bIsActive)
	{
		if (!bIsRegistered)
		{
			bIsRegistered = true;
			Notifier = System->RegisterContext(AsShared());
			if (Notifier)
			{
				Notifier->NotifyLayoutChanged(ITextInputMethodChangeNotifier::ELayoutChangeType::Created);
			}
		}
		bIsActive = true;
		Remember();
		System->ActivateContext(AsShared());
		return;
	}

	if (bIsComposing)
	{
		// Setting a field's value, as React does after each change, removes the underline.
		ShowComposition();
	}
	const FString OldText = KnownText;
	const FIntPoint OldSelection = KnownSelection;
	const FBox2f OldCaret = KnownCaret;
	Remember();
	if (Notifier)
	{
		if (!bIsComposing && !KnownText.Equals(OldText, ESearchCase::CaseSensitive))
		{
			Notifier->NotifyTextChanged(0, OldText.Len(), KnownText.Len());
		}
		if (!bIsComposing && KnownSelection != OldSelection)
		{
			Notifier->NotifySelectionChanged();
		}
		if (KnownCaret != OldCaret)
		{
			Notifier->NotifyLayoutChanged(ITextInputMethodChangeNotifier::ELayoutChangeType::Changed);
		}
	}
}

void FNativeWebUITextInput::Stop()
{
	if (!bIsActive)
	{
		return;
	}
	bIsActive = false;
	// Cancelling may delete the text being composed. Without a field, it stays.
	const TGuardValue<Rml::TextInputContext*> Guard(Field, nullptr);
	if (bIsComposing && Notifier)
	{
		Notifier->CancelComposition();
	}
	if (ITextInputMethodSystem* System = GetSystem())
	{
		System->DeactivateContext(AsShared());
	}
	bIsComposing = false;
	CompositionLength = 0;
}

void FNativeWebUITextInput::Unregister()
{
	HideVirtualKeyboard();
	Field = nullptr;
	Stop();
	ITextInputMethodSystem* System = GetSystem();
	if (System && bIsRegistered)
	{
		System->UnregisterContext(AsShared());
	}
	bIsRegistered = false;
}

void FNativeWebUITextInput::OnActivate(Rml::TextInputContext* InField)
{
	if (Field != InField)
	{
		Stop();
		HideVirtualKeyboard();
		Field = InField;
	}
}

void FNativeWebUITextInput::OnDeactivate(Rml::TextInputContext* InField)
{
	if (Field == InField && Field)
	{
		Field->SetCompositionRange(0, 0);
		Stop();
		HideVirtualKeyboard();
		Field = nullptr;
	}
}

void FNativeWebUITextInput::OnDestroy(Rml::TextInputContext* InField)
{
	if (Field == InField)
	{
		Field = nullptr;
		Stop();
		HideVirtualKeyboard();
	}
}

void FNativeWebUITextInput::GetSelectionRange(uint32& OutBegin, uint32& OutLength, ECaretPosition& OutCaret)
{
	int Begin = 0;
	int End = 0;
	if (Field)
	{
		Field->GetSelectionRange(Begin, End);
	}
	const FString Text = GetText();
	OutBegin = ToUnits(Text, Begin);
	OutLength = ToUnits(Text, End) - OutBegin;
	OutCaret = ECaretPosition::Ending;
}

void FNativeWebUITextInput::SetSelectionRange(const uint32 Begin, const uint32 Length, const ECaretPosition)
{
	if (Field)
	{
		const TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
		Output.bChanged = true;
		const FString Text = GetText();
		Field->SetSelectionRange(ToCharacters(Text, Begin), ToCharacters(Text, Begin + Length));
		Remember();
	}
}

void FNativeWebUITextInput::SetTextInRange(const uint32 Begin, const uint32 Length, const FString& Text)
{
	if (!Field)
	{
		return;
	}
	// Handled like typing, so that the field's length limit applies and the change reaches scripts and the game.
	const TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
	Output.bChanged = true;
	SetSelectionRange(Begin, Length, ECaretPosition::Ending);
	if (!Text.IsEmpty())
	{
		Context->ProcessTextInput(ToRml(Text));
	}
	else if (Length > 0)
	{
		Context->ProcessKeyDown(Rml::Input::KI_DELETE, 0);
	}
	// A script may have removed the field.
	if (Field)
	{
		ShowComposition();
		Remember();
	}
}

bool FNativeWebUITextInput::GetTextBounds(const uint32, const uint32, FVector2D& OutPosition, FVector2D& OutSize)
{
	// RmlUi only reports where the caret is, which is close enough for placing the list of suggestions.
	OutPosition = FVector2D(Geometry.LocalToAbsolute(Output.Caret.Min / Geometry.Scale));
	OutSize = FVector2D(Geometry.LocalToAbsolute(Output.Caret.Max / Geometry.Scale)) - OutPosition;
	return false;
}

void FNativeWebUITextInput::GetScreenBounds(FVector2D& OutPosition, FVector2D& OutSize)
{
	OutPosition = FVector2D(Geometry.GetAbsolutePosition());
	OutSize = FVector2D(Geometry.GetAbsoluteSize());
}

TSharedPtr<FGenericWindow> FNativeWebUITextInput::GetWindow()
{
	const TSharedPtr<SWidget> Pinned = Widget.Pin();
	const TSharedPtr<SWindow> Window = Pinned ? FSlateApplication::Get().FindWidgetWindow(Pinned.ToSharedRef()) : nullptr;
	return Window ? Window->GetNativeWindow() : nullptr;
}

void FNativeWebUITextInput::UpdateCompositionRange(const int32 Begin, const uint32 Length)
{
	CompositionBegin = Begin;
	CompositionLength = Length;
	ShowComposition();
}

void FNativeWebUITextInput::EndComposition()
{
	bIsComposing = false;
	CompositionLength = 0;
	ShowComposition();
}

FString FNativeWebUITextInput::GetText() const
{
	const Rml::Element* Focused = Field ? Context->GetFocusElement() : nullptr;
	return Focused ? FromRml(Focused->GetAttribute<Rml::String>("value", "")) : FString();
}

void FNativeWebUITextInput::ShowComposition()
{
	if (Field)
	{
		Output.bChanged = true;
		const FString Text = GetText();
		Field->SetCompositionRange(ToCharacters(Text, CompositionBegin), ToCharacters(Text, CompositionBegin + CompositionLength));
	}
}

void FNativeWebUITextInput::Remember()
{
	uint32 Begin = 0;
	uint32 Length = 0;
	ECaretPosition Caret;
	GetSelectionRange(Begin, Length, Caret);
	KnownText = GetText();
	KnownSelection = FIntPoint(Begin, Length);
	KnownCaret = Output.Caret;
}
