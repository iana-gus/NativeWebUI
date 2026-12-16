// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "SNativeWebUIInspector.h"

#if WITH_NATIVEWEBUI_INSPECTOR

#include "Dom/JsonValue.h"
#include "Misc/Paths.h"
#include "NativeWebUIBinding.h"
#include "NativeWebUIData.h"
#include "NativeWebUIRuntime.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSegmentedControl.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "NativeWebUIInspector"

namespace
{
	/** How often the panel reads the document again. */
	constexpr double RefreshInterval = 0.25;

	FString ToJson(const TSharedPtr<FJsonValue>& Value)
	{
		FString Text;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
		FJsonSerializer::Serialize(Value, FString(), Writer);
		return Text;
	}

	FString FormatEdges(const Rml::Box& Box, Rml::BoxArea Area)
	{
		using Rml::BoxEdge;
		using FInspector = SNativeWebUIInspector;
		return FString::Printf(TEXT("%s  %s  %s  %s"), *FInspector::FormatPixels(Box.GetEdge(Area, BoxEdge::Top)),
			*FInspector::FormatPixels(Box.GetEdge(Area, BoxEdge::Right)), *FInspector::FormatPixels(Box.GetEdge(Area, BoxEdge::Bottom)),
			*FInspector::FormatPixels(Box.GetEdge(Area, BoxEdge::Left)));
	}

	FString FormatSize(Rml::Vector2f Size)
	{
		return SNativeWebUIInspector::FormatPixels(Size.x) + TEXT(" × ") + SNativeWebUIInspector::FormatPixels(Size.y);
	}

	FSlateFontInfo MonoFont() { return FCoreStyle::GetDefaultFontStyle("Mono", 9); }
}

void SNativeWebUIInspector::Construct(const FArguments&)
{
	ShutdownHandle = FNativeWebUIInspector::OnShutdown.AddSP(this, &SNativeWebUIInspector::Clear);

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SButton)
				.ToolTipText(LOCTEXT("PickTip", "Point at an element in the game and click to select it. The click does not reach the game. "
					"Escape stops. In Play in Editor, Shift+F1 frees the mouse first."))
				.OnClicked_Lambda([this] {
					if (FNativeWebUIInspector::IsPicking())
					{
						FNativeWebUIInspector::StopPicking();
					}
					else
					{
						const TWeakPtr<SNativeWebUIInspector> Weak = SharedThis(this);
						FNativeWebUIInspector::StartPicking([Weak](FNativeWebUIInspectable* View, Rml::Element* Element) {
							if (const TSharedPtr<SNativeWebUIInspector> Panel = Weak.Pin())
							{
								Panel->Select(View, Element);
							}
						});
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text_Lambda([] {
						return FNativeWebUIInspector::IsPicking() ? LOCTEXT("StopPicking", "Stop picking") : LOCTEXT("Pick", "Pick an element");
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SAssignNew(ViewCombo, SComboBox<TSharedPtr<uint32>>)
				.OptionsSource(&ViewOptions)
				.ToolTipText(LOCTEXT("ViewTip", "The Native Web UI widgets that exist now, by document and size"))
				.OnGenerateWidget_Lambda([this](const TSharedPtr<uint32>& Id) { return SNew(STextBlock).Text(GetViewLabel(Id ? *Id : 0)); })
				.OnSelectionChanged_Lambda([this](const TSharedPtr<uint32>& Id, ESelectInfo::Type Type) {
					if (Id && Type != ESelectInfo::Direct)
					{
						SetView(*Id);
					}
				})
				[
					SNew(STextBlock).Text_Lambda([this] { return GetViewLabel(ViewId); })
				]
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SSplitter)
			+ SSplitter::Slot().Value(0.4f)
			[
				SNew(SBorder).BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				[
					SAssignNew(Tree, STreeView<TSharedPtr<FNode>>)
					.TreeItemsSource(&Roots)
					.SelectionMode(ESelectionMode::Single)
					.OnGetChildren_Lambda([this](TSharedPtr<FNode> Node, TArray<TSharedPtr<FNode>>& OutChildren) {
						Rml::Element* Element = Node && FNativeWebUIRuntime::IsRunning() ? Node->Element.get() : nullptr;
						for (int Index = 0; Element && Index < Element->GetNumChildren(); ++Index)
						{
							OutChildren.Add(GetNode(Element->GetChild(Index)));
						}
					})
					.OnGenerateRow_Lambda([](TSharedPtr<FNode> Node, const TSharedRef<STableViewBase>& Owner) {
						return SNew(STableRow<TSharedPtr<FNode>>, Owner)
						[
							SNew(STextBlock)
							.Font(MonoFont())
							.Text_Lambda([Node] {
								const Rml::Element* Element = FNativeWebUIRuntime::IsRunning() ? Node->Element.get() : nullptr;
								return Element ? FText::FromString(Describe(*Element)) : LOCTEXT("Removed", "(removed)");
							})
							.ColorAndOpacity_Lambda([Node] {
								Rml::Element* Element = FNativeWebUIRuntime::IsRunning() ? Node->Element.get() : nullptr;
								return Element && Element->IsVisible() ? FSlateColor::UseForeground() : FSlateColor::UseSubduedForeground();
							})
						];
					})
					.OnSelectionChanged_Lambda([this](TSharedPtr<FNode> Node, ESelectInfo::Type) {
						FNativeWebUIInspector::SetHighlight(GetView(), Node ? Node->Element.get() : nullptr);
						Status = FText::GetEmpty();
						Refresh();
					})
				]
			]
			+ SSplitter::Slot().Value(0.6f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
				[
					SNew(SSegmentedControl<int32>)
					.Value_Lambda([this] { return Page; })
					.OnValueChanged_Lambda([this](int32 NewPage) { Page = NewPage; })
					+ SSegmentedControl<int32>::Slot(0).Text(LOCTEXT("ElementPage", "Element"))
					+ SSegmentedControl<int32>::Slot(1).Text(LOCTEXT("ValuesPage", "Values"))
					+ SSegmentedControl<int32>::Slot(2).Text(LOCTEXT("LogPage", "Log"))
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SWidgetSwitcher)
					.WidgetIndex_Lambda([this] { return Page; })
					+ SWidgetSwitcher::Slot()[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Details, SVerticalBox)]]
					+ SWidgetSwitcher::Slot()[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Values, SVerticalBox)]]
					+ SWidgetSwitcher::Slot()
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(2.f)
						[
							SNew(SButton)
							.Text(LOCTEXT("ClearLog", "Clear"))
							.OnClicked_Lambda([this] {
								if (FNativeWebUIInspectable* View = GetView())
								{
									View->GetInspectedLog().Clear();
								}
								return FReply::Handled();
							})
						]
						+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(LogScroll, SScrollBox) + SScrollBox::Slot()[SAssignNew(Log, SVerticalBox)]]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
				[
					SNew(STextBlock).Text_Lambda([this] { return Status; }).ColorAndOpacity(FLinearColor(1.f, 0.45f, 0.3f)).AutoWrapText(true)
				]
			]
		]
	];
	RefreshViews();
	Refresh();
}

SNativeWebUIInspector::~SNativeWebUIInspector()
{
	FNativeWebUIInspector::OnShutdown.Remove(ShutdownHandle);
	FNativeWebUIInspector::StopPicking();
	FNativeWebUIInspector::SetHighlight(nullptr, nullptr);
	// Observer pointers must go before RmlUi stops.
	Roots.Reset();
	Nodes.Reset();
}

void SNativeWebUIInspector::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	if (CurrentTime >= NextRefreshTime)
	{
		NextRefreshTime = CurrentTime + RefreshInterval;
		RefreshViews();
		Refresh();
	}
}

FString SNativeWebUIInspector::FormatPixels(float Value)
{
	return FString::SanitizeFloat(FMath::RoundToDouble(Value * 100.0) / 100.0, 0);
}

FString SNativeWebUIInspector::Describe(const Rml::Element& Element)
{
	if (const Rml::ElementText* Text = rmlui_dynamic_cast<const Rml::ElementText*>(&Element))
	{
		FString Content = FromRml(Text->GetText()).TrimStartAndEnd().Replace(TEXT("\n"), TEXT(" "));
		if (Content.IsEmpty())
		{
			return TEXT("(white space)");
		}
		if (Content.Len() > 40)
		{
			Content = Content.Left(39) + TEXT("…");
		}
		return TEXT("\"") + Content + TEXT("\"");
	}
	FString Result = FromRml(Element.GetTagName());
	if (!Element.GetId().empty())
	{
		Result += TEXT("#") + FromRml(Element.GetId());
	}
	TArray<FString> Classes;
	FromRml(Element.GetClassNames()).ParseIntoArrayWS(Classes);
	for (const FString& Class : Classes)
	{
		Result += TEXT(".") + Class;
	}
	return Result;
}

TArray<SNativeWebUIInspector::FStyle> SNativeWebUIInspector::GetStyles(const Rml::Element& Element, Rml::Element* InheritedBy)
{
	TArray<FStyle> Styles;
	for (Rml::PropertiesIteratorView It = Element.IterateLocalProperties(InheritedBy); !It.AtEnd(); ++It)
	{
		const Rml::Pair<Rml::String, const Rml::Property&> Pair = *It;
		FStyle& Style = Styles.AddDefaulted_GetRef();
		Style.Name = FromRml(Pair.first);
		Style.Value = FromRml(Pair.second.ToString());
		if (const Rml::PropertySource* Source = Pair.second.source.get())
		{
			Style.SourcePath = FromRml(Source->path);
			Style.Source = FString::Printf(TEXT("%s:%d  %s"), *FPaths::GetCleanFilename(Style.SourcePath), Source->line_number,
				*FromRml(Source->rule_name));
		}
		else
		{
			Style.Source = TEXT("style attribute, script or inspector");
		}
	}
	Styles.Sort([](const FStyle& A, const FStyle& B) { return A.Name < B.Name; });
	return Styles;
}

void SNativeWebUIInspector::Select(FNativeWebUIInspectable* View, Rml::Element* Element)
{
	if (!View || !Element || !FNativeWebUIRuntime::IsRunning())
	{
		return;
	}
	if (View->InspectorId != ViewId)
	{
		SetView(View->InspectorId);
	}
	TArray<Rml::Element*> Chain;
	for (Rml::Element* Ancestor = Element->GetParentNode(); Ancestor; Ancestor = Ancestor->GetParentNode())
	{
		Chain.Insert(Ancestor, 0);
	}
	for (Rml::Element* Ancestor : Chain)
	{
		Tree->SetItemExpansion(GetNode(Ancestor), true);
	}
	const TSharedPtr<FNode> Node = GetNode(Element);
	Tree->SetSelection(Node);
	Tree->RequestScrollIntoView(Node);
	FNativeWebUIInspector::SetHighlight(View, Element);
	Page = 0;
	Refresh();
}

Rml::Element* SNativeWebUIInspector::GetSelected() const
{
	const TArray<TSharedPtr<FNode>> Selected = Tree->GetSelectedItems();
	return Selected.Num() > 0 && FNativeWebUIRuntime::IsRunning() ? Selected[0]->Element.get() : nullptr;
}

FNativeWebUIInspectable* SNativeWebUIInspector::GetView() const
{
	return FNativeWebUIInspector::FindView(ViewId);
}

bool SNativeWebUIInspector::SetStyle(const FString& Name, const FString& Value)
{
	Rml::Element* Element = GetSelected();
	FNativeWebUIInspectable* View = GetView();
	if (!Element || !View || Name.IsEmpty())
	{
		return false;
	}
	bool bValid = true;
	if (Value.IsEmpty())
	{
		Element->RemoveProperty(ToRml(Name));
	}
	else
	{
		bValid = Element->SetProperty(ToRml(Name), ToRml(Value));
	}
	Status = bValid ? FText::GetEmpty() : FText::Format(LOCTEXT("InvalidStyle", "\"{0}: {1}\" is not a valid style."), FText::FromString(Name), FText::FromString(Value));
	View->MarkInspectedChanged();
	Refresh();
	return bValid;
}

void SNativeWebUIInspector::SetValue(const FString& Name, const FString& Json)
{
	FNativeWebUIInspectable* View = GetView();
	if (!View)
	{
		return;
	}
	// Wrapped in an array, a number or string parses too. Text that is not JSON becomes a string.
	TArray<TSharedPtr<FJsonValue>> Parsed;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(TEXT("[") + Json + TEXT("]"));
	const bool bIsJson = FJsonSerializer::Deserialize(Reader, Parsed) && Parsed.Num() == 1;
	View->GetInspectedData().SetValue(Name, bIsJson ? Parsed[0] : MakeShared<FJsonValueString>(Json));
	Status = FText::GetEmpty();
	Refresh();
}

TSharedPtr<SNativeWebUIInspector::FNode> SNativeWebUIInspector::GetNode(Rml::Element* Element)
{
	TSharedPtr<FNode>& Node = Nodes.FindOrAdd(Element);
	// An element may have been freed and another created at its address.
	if (!Node || Node->Element.get() != Element)
	{
		Node = ::MakeShared<FNode>(*Element);
	}
	return Node;
}

void SNativeWebUIInspector::SetView(uint32 InspectorId)
{
	if (ViewId == InspectorId)
	{
		return;
	}
	ViewId = InspectorId;
	Roots.Reset();
	Nodes.Reset();
	Tree->ClearSelection();
	Tree->RequestTreeRefresh();
	FNativeWebUIInspector::SetHighlight(nullptr, nullptr);
	for (const TSharedPtr<uint32>& Option : ViewOptions)
	{
		if (*Option == ViewId)
		{
			ViewCombo->SetSelectedItem(Option);
		}
	}
	Refresh();
}

void SNativeWebUIInspector::Clear()
{
	ViewId = 0;
	Roots.Reset();
	Nodes.Reset();
	ViewOptions.Reset();
	if (Tree)
	{
		Tree->ClearSelection();
		Tree->RebuildList();
	}
	if (ViewCombo)
	{
		ViewCombo->RefreshOptions();
	}
}

void SNativeWebUIInspector::RefreshViews()
{
	if (!FNativeWebUIRuntime::IsRunning())
	{
		return;
	}
	const TArray<FNativeWebUIInspectable*>& Views = FNativeWebUIInspector::GetViews();
	bool bSame = Views.Num() == ViewOptions.Num();
	for (int32 Index = 0; bSame && Index < Views.Num(); ++Index)
	{
		bSame = Views[Index]->InspectorId == *ViewOptions[Index];
	}
	if (!bSame)
	{
		ViewOptions.Reset();
		for (const FNativeWebUIInspectable* View : Views)
		{
			ViewOptions.Add(MakeShared<uint32>(View->InspectorId));
		}
		ViewCombo->RefreshOptions();
	}
	if (!GetView())
	{
		// Prefers a widget that is on screen.
		const FNativeWebUIInspectable* const* OnScreen = Views.FindByPredicate([](const FNativeWebUIInspectable* View) {
			return View->GetInspectedDocument() && View->PaintFrame + 2 >= GFrameCounter;
		});
		SetView(OnScreen ? (*OnScreen)->InspectorId : Views.Num() > 0 ? Views[0]->InspectorId : 0);
	}
}

void SNativeWebUIInspector::Refresh()
{
	if (!FNativeWebUIRuntime::IsRunning() || !Tree)
	{
		return;
	}
	FNativeWebUIInspectable* View = GetView();
	Rml::Element* Document = View ? View->GetInspectedDocument() : nullptr;
	// A reloaded document is a new element.
	if (Roots.Num() != (Document ? 1 : 0) || (Document && Roots[0]->Element.get() != Document))
	{
		Roots.Reset();
		Nodes.Reset();
		if (Document)
		{
			Roots.Add(GetNode(Document));
			Tree->SetItemExpansion(Roots[0], true);
		}
	}
	for (auto It = Nodes.CreateIterator(); It; ++It)
	{
		if (!It.Value()->Element.get())
		{
			It.RemoveCurrent();
		}
	}
	Tree->RequestTreeRefresh();
	if (!GetSelected() && Tree->GetNumItemsSelected() > 0)
	{
		Tree->ClearSelection();
	}

	// Rows are only made again when they change, and not while one is being edited.
	if (Details && !Details->HasFocusedDescendants())
	{
		Fill(*Details, ShownDetails, MakeDetailRows(), false);
	}
	if (Values && !Values->HasFocusedDescendants())
	{
		Fill(*Values, ShownValues, MakeValueRows(), false);
	}
	if (Log && View && View->GetInspectedLog().Revision != ShownLogRevision)
	{
		ShownLogRevision = View->GetInspectedLog().Revision;
		Fill(*Log, ShownLog, MakeLogRows(), false);
		LogScroll->ScrollToEnd();
	}
}

TArray<SNativeWebUIInspector::FRow> SNativeWebUIInspector::MakeDetailRows() const
{
	TArray<FRow> Rows;
	Rml::Element* Element = GetSelected();
	if (!Element)
	{
		Rows.Add({ ERowKind::Info, FString(), GetView() ? TEXT("Select an element in the tree, or pick one in the game.")
			: TEXT("No Native Web UI widget exists.") });
		return Rows;
	}
	const auto Header = [&](const FString& Name) { Rows.Add({ ERowKind::Header, Name }); };
	const auto Info = [&](const FString& Name, const FString& Value) { Rows.Add({ ERowKind::Info, Name, Value }); };

	Header(TEXT("Element"));
	Info(TEXT("Selector"), FromRml(Element->GetAddress(false, true)));
	if (const Rml::ElementText* Text = rmlui_dynamic_cast<const Rml::ElementText*>(Element))
	{
		Info(TEXT("Text"), FromRml(Text->GetText()));
	}
	const Rml::StringList PseudoClasses = Element->GetActivePseudoClasses();
	if (!PseudoClasses.empty())
	{
		FString Joined;
		for (const Rml::String& PseudoClass : PseudoClasses)
		{
			Joined += (Joined.IsEmpty() ? TEXT(":") : TEXT("  :")) + FromRml(PseudoClass);
		}
		Info(TEXT("Pseudo-classes"), Joined);
	}
	if (!Element->IsVisible())
	{
		Info(TEXT("Visible"), TEXT("no"));
	}

	Header(TEXT("Box, in pixels"));
	const Rml::Box& Box = Element->GetBox();
	const Rml::Vector2f Offset = Element->GetAbsoluteOffset(Rml::BoxArea::Border);
	Info(TEXT("Position"), FormatPixels(Offset.x) + TEXT(", ") + FormatPixels(Offset.y));
	Info(TEXT("Size"), FormatSize(Box.GetSize(Rml::BoxArea::Border)));
	Info(TEXT("Content"), FormatSize(Box.GetSize(Rml::BoxArea::Content)));
	Info(TEXT("Padding"), FormatEdges(Box, Rml::BoxArea::Padding));
	Info(TEXT("Border"), FormatEdges(Box, Rml::BoxArea::Border));
	Info(TEXT("Margin"), FormatEdges(Box, Rml::BoxArea::Margin));

	const Rml::ElementAttributes& Attributes = Element->GetAttributes();
	if (!Attributes.empty())
	{
		Header(TEXT("Attributes"));
		TArray<FRow> Sorted;
		for (const auto& Attribute : Attributes)
		{
			Sorted.Add({ ERowKind::Info, FromRml(Attribute.first), FromRml(Attribute.second.Get<Rml::String>()) });
		}
		Sorted.Sort([](const FRow& A, const FRow& B) { return A.Name < B.Name; });
		Rows.Append(Sorted);
	}

	if (rmlui_dynamic_cast<const Rml::ElementText*>(Element))
	{
		return Rows;
	}
	Header(TEXT("Styles"));
	TSet<FString> Own;
	for (const FStyle& Style : GetStyles(*Element))
	{
		Own.Add(Style.Name);
		Rows.Add({ ERowKind::Style, Style.Name, Style.Value, Style.Source, Style.SourcePath });
	}
	Rows.Add({ ERowKind::AddStyle });
	for (Rml::Element* Ancestor = Element->GetParentNode(); Ancestor; Ancestor = Ancestor->GetParentNode())
	{
		const TArray<FStyle> Inherited = GetStyles(*Ancestor, Element);
		if (Inherited.Num() == 0)
		{
			continue;
		}
		Header(TEXT("Inherited from ") + Describe(*Ancestor));
		for (const FStyle& Style : Inherited)
		{
			const bool bOverridden = Own.Contains(Style.Name);
			Own.Add(Style.Name);
			Rows.Add({ bOverridden ? ERowKind::Overridden : ERowKind::Inherited, Style.Name, Style.Value, Style.Source, Style.SourcePath });
		}
	}
	return Rows;
}

TArray<SNativeWebUIInspector::FRow> SNativeWebUIInspector::MakeValueRows() const
{
	TArray<FRow> Rows;
	FNativeWebUIInspectable* View = GetView();
	if (!View)
	{
		return Rows;
	}
	const FNativeWebUIData& Data = View->GetInspectedData();
	TArray<FString> Names = Data.GetBinding().GetNames();
	Names.Sort();
	if (Names.Num() == 0)
	{
		Rows.Add({ ERowKind::Info, FString(), TEXT("No values are set. The game sets them with Set UI Value.") });
	}
	for (const FString& Name : Names)
	{
		Rows.Add({ ERowKind::Value, Name, ToJson(Data.GetValue(Name)) });
	}
	return Rows;
}

TArray<SNativeWebUIInspector::FRow> SNativeWebUIInspector::MakeLogRows() const
{
	TArray<FRow> Rows;
	FNativeWebUIInspectable* View = GetView();
	if (!View)
	{
		return Rows;
	}
	for (const FNativeWebUILog::FLine& Line : View->GetInspectedLog().Lines)
	{
		const ERowKind Kind = Line.Verbosity <= ELogVerbosity::Error ? ERowKind::LogError
			: Line.Verbosity == ELogVerbosity::Warning ? ERowKind::LogWarning : ERowKind::LogInfo;
		Rows.Add({ Kind, FString(), Line.Text });
	}
	return Rows;
}

void SNativeWebUIInspector::Fill(SVerticalBox& Box, TArray<FRow>& Shown, TArray<FRow>&& Rows, bool bForce)
{
	if (!bForce && Rows == Shown)
	{
		return;
	}
	Shown = MoveTemp(Rows);
	Box.ClearChildren();
	for (const FRow& Row : Shown)
	{
		Box.AddSlot().AutoHeight().Padding(4.f, Row.Kind == ERowKind::Header ? 8.f : 1.f, 4.f, 1.f)[MakeRow(Row)];
	}
}

TSharedRef<SWidget> SNativeWebUIInspector::MakeRow(const FRow& Row)
{
	const FString Name = Row.Name;
	const auto NameColumn = [&] {
		return SNew(SBox).WidthOverride(210.f)[SNew(STextBlock).Text(FText::FromString(Name)).Font(MonoFont())];
	};
	const auto Note = [&] {
		return SNew(STextBlock)
			.Text(FText::FromString(Row.Note))
			.ToolTipText(FText::FromString(Row.NoteTooltip))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground());
	};
	switch (Row.Kind)
	{
	case ERowKind::Header:
		return SNew(STextBlock).Text(FText::FromString(Row.Name)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10));

	case ERowKind::Info:
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[NameColumn()]
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(FText::FromString(Row.Value)).Font(MonoFont()).AutoWrapText(true)];

	case ERowKind::Style:
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[NameColumn()]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SEditableTextBox)
				.Text(FText::FromString(Row.Value))
				.Font(MonoFont())
				.ToolTipText(LOCTEXT("StyleTip", "Press Enter to give the element this value as a style of its own. Empty it to remove a style "
					"set by the inspector or a script. React may set its own styles again when it renders."))
				.OnTextCommitted_Lambda([this, Name](const FText& Text, ETextCommit::Type Commit) {
					if (Commit == ETextCommit::OnEnter)
					{
						SetStyle(Name, Text.ToString().TrimStartAndEnd());
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Note()];

	case ERowKind::Inherited:
	case ERowKind::Overridden:
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[NameColumn()]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Row.Kind == ERowKind::Overridden ? FText::Format(LOCTEXT("Overridden", "{0}   (overridden)"), FText::FromString(Row.Value))
					: FText::FromString(Row.Value))
				.Font(MonoFont())
				.ColorAndOpacity(Row.Kind == ERowKind::Overridden ? FSlateColor::UseSubduedForeground() : FSlateColor::UseForeground())
			]
			+ SHorizontalBox::Slot().AutoWidth()[Note()];

	case ERowKind::AddStyle:
		return SNew(SEditableTextBox)
			.HintText(LOCTEXT("AddStyle", "Add a style, such as  color: red  then press Enter"))
			.Font(MonoFont())
			.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type Commit) {
				FString Property, Value;
				if (Commit == ETextCommit::OnEnter && Text.ToString().Split(TEXT(":"), &Property, &Value))
				{
					SetStyle(Property.TrimStartAndEnd(), Value.TrimStartAndEnd().TrimChar(TEXT(';')));
				}
			});

	case ERowKind::Value:
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[NameColumn()]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SEditableTextBox)
				.Text(FText::FromString(Row.Value))
				.Font(MonoFont())
				.ToolTipText(LOCTEXT("ValueTip", "JSON. Press Enter to set it, as Set UI Value does. Text that is not JSON becomes a string."))
				.OnTextCommitted_Lambda([this, Name](const FText& Text, ETextCommit::Type Commit) {
					if (Commit == ETextCommit::OnEnter)
					{
						SetValue(Name, Text.ToString());
					}
				})
			];

	default:
		return SNew(STextBlock)
			.Text(FText::FromString(Row.Value))
			.Font(MonoFont())
			.AutoWrapText(true)
			.ColorAndOpacity(Row.Kind == ERowKind::LogError ? FLinearColor(1.f, 0.35f, 0.3f)
				: Row.Kind == ERowKind::LogWarning ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor::White);
	}
}

FText SNativeWebUIInspector::GetViewLabel(uint32 InspectorId) const
{
	const FNativeWebUIInspectable* View = FNativeWebUIInspector::FindView(InspectorId);
	if (!View || !FNativeWebUIRuntime::IsRunning())
	{
		return LOCTEXT("NoView", "No Native Web UI widget");
	}
	const Rml::ElementDocument* Document = View->GetInspectedDocument();
	const Rml::Context* Context = View->GetInspectedContext();
	const FString Name = Document ? FPaths::GetCleanFilename(FromRml(Document->GetSourceURL())) : TEXT("(no document)");
	const Rml::Vector2i Size = Context ? Context->GetDimensions() : Rml::Vector2i(0, 0);
	const bool bOnScreen = View->PaintFrame + 2 >= GFrameCounter;
	return FText::FromString(FString::Printf(TEXT("%s   %d × %d%s"), *Name, Size.x, Size.y, bOnScreen ? TEXT("") : TEXT("   (not on screen)")));
}

#undef LOCTEXT_NAMESPACE

#endif
