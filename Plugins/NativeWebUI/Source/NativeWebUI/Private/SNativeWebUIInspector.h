// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "NativeWebUIInspector.h"

#if WITH_NATIVEWEBUI_INSPECTOR

#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"

class SVerticalBox;
class SScrollBox;
template <typename OptionType> class SComboBox;

/**
 * The inspector's panel: a list of widgets, the element tree of the chosen one, and the selected element's box, attributes and
 * styles, which can be changed. Also the widget's values, which can be changed too, and its log.
 */
class SNativeWebUIInspector final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNativeWebUIInspector) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SNativeWebUIInspector() override;
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	/** Shows a view and selects one of its elements, expanding the tree down to it. */
	void Select(FNativeWebUIInspectable* View, Rml::Element* Element);
	Rml::Element* GetSelected() const;
	FNativeWebUIInspectable* GetView() const;

	/** Gives the selected element a style of its own, as a style attribute would. An empty value removes it. Returns false if invalid. */
	bool SetStyle(const FString& Name, const FString& Value);

	/** Sets a value of the view from JSON, or from plain text as a string. */
	void SetValue(const FString& Name, const FString& Json);

	/** Pixels to two decimals at most, without trailing zeros. */
	static FString FormatPixels(float Value);

	/** Like a selector: tag, #id and .classes, or the text of a text node in quotes. */
	static FString Describe(const Rml::Element& Element);

	struct FStyle
	{
		FString Name;
		FString Value;
		/** File name, line and selector, or where a style without a rule came from. */
		FString Source;
		/** The full path of the stylesheet, if any. */
		FString SourcePath;
	};

	/** The properties an element sets itself, by name. With InheritedBy, only those that element inherits. */
	static TArray<FStyle> GetStyles(const Rml::Element& Element, Rml::Element* InheritedBy = nullptr);

private:
	struct FNode
	{
		explicit FNode(Rml::Element& InElement) : Element(InElement.GetObserverPtr()) {}
		Rml::ObserverPtr<Rml::Element> Element;
	};

	enum class ERowKind : uint8 { Header, Info, Style, Inherited, Overridden, AddStyle, Value, LogInfo, LogWarning, LogError };

	struct FRow
	{
		ERowKind Kind = ERowKind::Info;
		FString Name;
		FString Value;
		FString Note;
		FString NoteTooltip;

		bool operator==(const FRow& Other) const
		{
			return Kind == Other.Kind && Name == Other.Name && Value == Other.Value && Note == Other.Note && NoteTooltip == Other.NoteTooltip;
		}
	};

	TSharedPtr<FNode> GetNode(Rml::Element* Element);
	void SetView(uint32 InspectorId);
	void Clear();
	void RefreshViews();
	void Refresh();

	TArray<FRow> MakeDetailRows() const;
	TArray<FRow> MakeValueRows() const;
	TArray<FRow> MakeLogRows() const;
	TSharedRef<SWidget> MakeRow(const FRow& Row);
	void Fill(SVerticalBox& Box, TArray<FRow>& Shown, TArray<FRow>&& Rows, bool bForce);

	FText GetViewLabel(uint32 InspectorId) const;

	uint32 ViewId = 0;
	TArray<TSharedPtr<FNode>> Roots;
	TMap<Rml::Element*, TSharedPtr<FNode>> Nodes;
	TSharedPtr<STreeView<TSharedPtr<FNode>>> Tree;
	TArray<TSharedPtr<uint32>> ViewOptions;
	TSharedPtr<SComboBox<TSharedPtr<uint32>>> ViewCombo;

	int32 Page = 0;
	TSharedPtr<SVerticalBox> Details;
	TSharedPtr<SVerticalBox> Values;
	TSharedPtr<SVerticalBox> Log;
	TSharedPtr<SScrollBox> LogScroll;
	TArray<FRow> ShownDetails;
	TArray<FRow> ShownValues;
	TArray<FRow> ShownLog;
	uint32 ShownLogRevision = 0;
	FText Status;
	double NextRefreshTime = 0.0;
	FDelegateHandle ShutdownHandle;
};

#endif
