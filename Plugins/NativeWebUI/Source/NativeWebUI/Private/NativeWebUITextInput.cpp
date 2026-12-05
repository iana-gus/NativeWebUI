// SPDX-License-Identifier: MIT

#include "NativeWebUITextInput.h"

#include "Framework/Application/SlateApplication.h"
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
}

void FNativeWebUITextInput::Update(const TSharedRef<SWidget>& InWidget, const FGeometry& InGeometry)
{
	Widget = InWidget;
	Geometry = InGeometry;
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
		Field = InField;
	}
}

void FNativeWebUITextInput::OnDeactivate(Rml::TextInputContext* InField)
{
	if (Field == InField && Field)
	{
		Field->SetCompositionRange(0, 0);
		Stop();
		Field = nullptr;
	}
}

void FNativeWebUITextInput::OnDestroy(Rml::TextInputContext* InField)
{
	if (Field == InField)
	{
		Field = nullptr;
		Stop();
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
