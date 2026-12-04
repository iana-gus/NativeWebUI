// SPDX-License-Identifier: MIT

#include "NativeWebUIWidget.h"

#include "SNativeWebUI.h"

#define LOCTEXT_NAMESPACE "NativeWebUI"

bool UNativeWebUIWidget::LoadDocument(const FString& Path)
{
	DocumentPath = Path;
	return Slate && Slate->LoadDocument(Path);
}

bool UNativeWebUIWidget::SetElementText(const FString& ElementId, const FText& Text)
{
	return Slate && Slate->SetElementText(ElementId, Text.ToString());
}

bool UNativeWebUIWidget::SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled)
{
	return Slate && Slate->SetElementClass(ElementId, ClassName, bEnabled);
}

bool UNativeWebUIWidget::SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value)
{
	return Slate && Slate->SetElementStyle(ElementId, Property, Value);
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
#endif

TSharedRef<SWidget> UNativeWebUIWidget::RebuildWidget()
{
	Slate = SNew(SNativeWebUI)
		.DocumentPath(DocumentPath)
		.OnElementClicked_Lambda([WeakThis = TWeakObjectPtr<UNativeWebUIWidget>(this)](const FString& ElementId) {
			if (UNativeWebUIWidget* This = WeakThis.Get())
			{
				This->OnElementClicked.Broadcast(ElementId);
			}
		});
	return Slate.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
