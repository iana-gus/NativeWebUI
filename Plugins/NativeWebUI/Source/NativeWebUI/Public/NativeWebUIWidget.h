// SPDX-License-Identifier: MIT

#pragma once

#include "Components/Widget.h"
#include "CoreMinimal.h"

#include "NativeWebUIWidget.generated.h"

class SNativeWebUI;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNativeWebUIElementClickedEvent, const FString&, ElementId);

/** UMG widget that displays a markup document. Give it a size through its slot; it has no intrinsic size. */
UCLASS(meta = (DisplayName = "Native Web UI"))
class NATIVEWEBUI_API UNativeWebUIWidget : public UWidget
{
	GENERATED_BODY()

public:
	/** Document shown when the widget is created, such as "/Game/UI/Hud.rml" or "UI/Hud.rml". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Native Web UI")
	FString DocumentPath;

	/** Called with the id of the clicked element, or of its nearest ancestor that has one. */
	UPROPERTY(BlueprintAssignable, Category = "Native Web UI")
	FNativeWebUIElementClickedEvent OnElementClicked;

	/** Shows another document. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool LoadDocument(const FString& Path);

	/** Replaces an element's contents with plain text. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementText(const FString& ElementId, const FText& Text);

	/** Adds or removes a style class. */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled);

	/** Sets an inline style property, such as "width" to "50%". */
	UFUNCTION(BlueprintCallable, Category = "Native Web UI")
	bool SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value);

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TSharedPtr<SNativeWebUI> Slate;
};
