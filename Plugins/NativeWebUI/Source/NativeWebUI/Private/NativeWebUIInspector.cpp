// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIInspector.h"

#if WITH_NATIVEWEBUI_INSPECTOR

#include "Fonts/FontMeasure.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "NativeWebUIRuntime.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "SNativeWebUIInspector.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Docking/SDockTab.h"

#if WITH_EDITOR
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#endif

#define LOCTEXT_NAMESPACE "NativeWebUIInspector"

namespace
{
	TArray<FNativeWebUIInspectable*> GViews;
	uint32 GNextId = 1;
	uint32 GHighlightView = 0;
	/** RmlUi exports only the members of ObserverPtr that it uses itself, which do not include the default constructor. */
	TOptional<Rml::ObserverPtr<Rml::Element>> GHighlight;

	/** Views painted this long ago may no longer be on screen. */
	constexpr uint64 RecentFrames = 2;

	bool IsText(const Rml::Element* Element) { return rmlui_dynamic_cast<const Rml::ElementText*>(Element) != nullptr; }

	/** The innermost visible element at a point in pixels relative to the document's context, or null. */
	Rml::Element* FindIn(Rml::Element* Element, const Rml::Vector2f Point)
	{
		if (!Element->IsVisible())
		{
			return nullptr;
		}
		// Later children are drawn over earlier ones. Stacking by z-index is not taken into account.
		for (int Index = Element->GetNumChildren() - 1; Index >= 0; --Index)
		{
			if (Rml::Element* Found = FindIn(Element->GetChild(Index), Point))
			{
				return Found;
			}
		}
		Rml::Vector2f Projected = Point;
		if (IsText(Element) || !Element->Project(Projected) || !Element->IsPointWithinElement(Projected))
		{
			return nullptr;
		}
		Rml::Rectanglei Clip;
		return !Rml::ElementUtilities::GetClippingRegion(Element, Clip) || Clip.Contains(Rml::Vector2i(Projected)) ? Element : nullptr;
	}

	/**
	 * Highlights the element under the mouse. A click selects it and is kept from the game, including its release; Escape stops.
	 * Removes itself when done.
	 */
	class FPicker final : public IInputProcessor
	{
	public:
		explicit FPicker(TFunction<void(FNativeWebUIInspectable*, Rml::Element*)> InOnPicked) : OnPicked(MoveTemp(InOnPicked)) {}

		virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor> Cursor) override
		{
			if (!bPicked)
			{
				FNativeWebUIInspectable* View = nullptr;
				Rml::Element* Element = FNativeWebUIInspector::FindElementAt(FVector2f(Cursor->GetPosition()), View);
				FNativeWebUIInspector::SetHighlight(View, Element);
			}
		}

		virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& Event) override
		{
			if (bPicked)
			{
				return true;
			}
			FNativeWebUIInspectable* View = nullptr;
			Rml::Element* Element = FNativeWebUIInspector::FindElementAt(FVector2f(Event.GetScreenSpacePosition()), View);
			if (!Element)
			{
				// Lets the click through, so that the inspector itself and other windows can still be used.
				return false;
			}
			bPicked = true;
			FNativeWebUIInspector::SetHighlight(View, Element);
			OnPicked(View, Element);
			return true;
		}

		virtual bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent&) override
		{
			if (!bPicked)
			{
				return false;
			}
			// Destroys this object.
			FNativeWebUIInspector::StopPicking();
			return true;
		}

		virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
		{
			if (Event.GetKey() != EKeys::Escape)
			{
				return false;
			}
			FNativeWebUIInspector::StopPicking();
			return true;
		}

		virtual const TCHAR* GetDebugName() const override { return TEXT("NativeWebUIInspectorPicker"); }

	private:
		TFunction<void(FNativeWebUIInspectable*, Rml::Element*)> OnPicked;
		bool bPicked = false;
	};

	TSharedPtr<FPicker> GPicker;

	FAutoConsoleCommand OpenCommand(TEXT("NativeWebUI.Inspector"),
		TEXT("Opens the Native Web UI inspector, which shows the elements, styles, values and log of each Native Web UI widget."),
		FConsoleCommandDelegate::CreateStatic(&FNativeWebUIInspector::Open));

	FLinearColor Translucent(uint8 R, uint8 G, uint8 B) { return FLinearColor(FColor(R, G, B)).CopyWithNewOpacity(0.55f); }

	/** Fills the area between two boxes, as browsers' inspectors show margins, borders and padding. */
	void DrawRing(FSlateWindowElementList& OutElements, int32 LayerId, const FGeometry& Geometry, float Scale, const FBox2f& Outer,
		const FBox2f& Inner, const FLinearColor& Color)
	{
		const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const auto Fill = [&](FVector2f Min, FVector2f Max) {
			if (Max.X > Min.X && Max.Y > Min.Y)
			{
				FSlateDrawElement::MakeBox(OutElements, LayerId,
					Geometry.ToPaintGeometry((Max - Min) / Scale, FSlateLayoutTransform(Min / Scale)), Brush, ESlateDrawEffect::None, Color);
			}
		};
		Fill(Outer.Min, FVector2f(Outer.Max.X, Inner.Min.Y));
		Fill(FVector2f(Outer.Min.X, Inner.Max.Y), Outer.Max);
		Fill(FVector2f(Outer.Min.X, Inner.Min.Y), FVector2f(Inner.Min.X, Inner.Max.Y));
		Fill(FVector2f(Inner.Max.X, Inner.Min.Y), FVector2f(Outer.Max.X, Inner.Max.Y));
	}

	FBox2f Expand(const FBox2f& Box, const Rml::Box& Edges, Rml::BoxArea Area, float Sign)
	{
		using Rml::BoxEdge;
		return FBox2f(Box.Min - Sign * FVector2f(Edges.GetEdge(Area, BoxEdge::Left), Edges.GetEdge(Area, BoxEdge::Top)),
			Box.Max + Sign * FVector2f(Edges.GetEdge(Area, BoxEdge::Right), Edges.GetEdge(Area, BoxEdge::Bottom)));
	}
}

void FNativeWebUILog::Add(ELogVerbosity::Type Verbosity, const FString& Text)
{
	if (Lines.Num() >= FNativeWebUIInspector::MaxLogLines)
	{
		Lines.RemoveAt(0, Lines.Num() - FNativeWebUIInspector::MaxLogLines + 1, EAllowShrinking::No);
	}
	Lines.Add({ Verbosity, Text });
	++Revision;
}

void FNativeWebUILog::Clear()
{
	Lines.Reset();
	++Revision;
}

FSimpleMulticastDelegate FNativeWebUIInspector::OnShutdown;
const FName FNativeWebUIInspector::TabName("NativeWebUIInspector");

void FNativeWebUIInspector::Register(FNativeWebUIInspectable& View)
{
	View.InspectorId = GNextId++;
	GViews.Add(&View);
}

void FNativeWebUIInspector::Unregister(FNativeWebUIInspectable& View)
{
	GViews.Remove(&View);
	if (GHighlightView == View.InspectorId)
	{
		SetHighlight(nullptr, nullptr);
	}
}

const TArray<FNativeWebUIInspectable*>& FNativeWebUIInspector::GetViews()
{
	return GViews;
}

FNativeWebUIInspectable* FNativeWebUIInspector::FindView(uint32 InspectorId)
{
	FNativeWebUIInspectable* const* Found = GViews.FindByPredicate([InspectorId](const FNativeWebUIInspectable* View) {
		return View->InspectorId == InspectorId;
	});
	return Found ? *Found : nullptr;
}

void FNativeWebUIInspector::Open()
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	// In a game, Unreal opens a nomad tab in a window of its own.
	RegisterTab();
	FGlobalTabmanager::Get()->TryInvokeTab(TabName);
}

void FNativeWebUIInspector::RegisterTab()
{
	if (!FSlateApplication::IsInitialized() || FGlobalTabmanager::Get()->HasTabSpawner(TabName))
	{
		return;
	}
	FTabSpawnerEntry& Entry = FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&) {
		return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SNativeWebUIInspector)];
	}))
	.SetDisplayName(LOCTEXT("Title", "Native Web UI Inspector"))
	.SetTooltipText(LOCTEXT("Tooltip", "Shows the elements, styles, values and log of each Native Web UI widget. In a game, run NativeWebUI.Inspector in the console."))
	.SetMenuType(ETabSpawnerMenuType::Hidden);
#if WITH_EDITOR
	if (GIsEditor)
	{
		Entry.SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsDebugCategory()).SetMenuType(ETabSpawnerMenuType::Enabled);
	}
#endif
}

void FNativeWebUIInspector::SetHighlight(FNativeWebUIInspectable* View, Rml::Element* Element)
{
	GHighlightView = View && Element ? View->InspectorId : 0;
	GHighlight.Reset();
	if (View && Element)
	{
		GHighlight.Emplace(Element->GetObserverPtr());
	}
}

Rml::Element* FNativeWebUIInspector::GetHighlight()
{
	return GHighlight ? GHighlight->get() : nullptr;
}

int32 FNativeWebUIInspector::Paint(FNativeWebUIInspectable& View, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId)
{
	View.PaintGeometry = Geometry;
	View.PaintFrame = GFrameCounter;
	Rml::Element* Element = GetHighlight();
	if (!Element || GHighlightView != View.InspectorId || !View.GetInspectedDocument()
		|| Element->GetOwnerDocument() != View.GetInspectedDocument())
	{
		return LayerId;
	}

	// The document's pixels are physical; Slate's local space divides them by the scale.
	const float Scale = Geometry.Scale;
	const Rml::Box& Box = Element->GetBox();
	const Rml::Vector2f Offset = Element->GetAbsoluteOffset(Rml::BoxArea::Border);
	const Rml::Vector2f Size = Box.GetSize(Rml::BoxArea::Border);
	const FBox2f Border(FVector2f(Offset.x, Offset.y), FVector2f(Offset.x + Size.x, Offset.y + Size.y));
	const FBox2f Margin = Expand(Border, Box, Rml::BoxArea::Margin, 1.f);
	const FBox2f Padding = Expand(Border, Box, Rml::BoxArea::Border, -1.f);
	const FBox2f Content = Expand(Padding, Box, Rml::BoxArea::Padding, -1.f);

	const int32 Layer = LayerId + 1;
	DrawRing(OutElements, Layer, Geometry, Scale, Margin, Border, Translucent(246, 178, 107));
	DrawRing(OutElements, Layer, Geometry, Scale, Border, Padding, Translucent(255, 229, 153));
	DrawRing(OutElements, Layer, Geometry, Scale, Padding, Content, Translucent(147, 196, 125));
	DrawRing(OutElements, Layer, Geometry, Scale, Content, FBox2f(Content.Min, Content.Min), Translucent(111, 168, 220));

	// A label with the element's name and size, above it if there is room, otherwise below.
	const FString Label = FString::Printf(TEXT("%s  %s × %s"), *SNativeWebUIInspector::Describe(*Element),
		*SNativeWebUIInspector::FormatPixels(Size.x), *SNativeWebUIInspector::FormatPixels(Size.y));
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 9);
	const FVector2f TextSize = FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label, Font));
	const FVector2f Padded = TextSize + FVector2f(8.f, 4.f);
	const FVector2f WidgetSize = Geometry.GetLocalSize();
	FVector2f Position(Border.Min.X / Scale, Border.Min.Y / Scale - Padded.Y - 2.f);
	if (Position.Y < 0.f)
	{
		Position.Y = FMath::Min(Border.Max.Y / Scale + 2.f, WidgetSize.Y - Padded.Y);
	}
	Position.X = FMath::Clamp(Position.X, 0.f, FMath::Max(0.f, WidgetSize.X - Padded.X));
	FSlateDrawElement::MakeBox(OutElements, Layer + 1, Geometry.ToPaintGeometry(Padded, FSlateLayoutTransform(Position)),
		FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, FLinearColor(0.02f, 0.02f, 0.03f, 0.9f));
	FSlateDrawElement::MakeText(OutElements, Layer + 2, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Position + FVector2f(4.f, 2.f))),
		Label, Font, ESlateDrawEffect::None, FLinearColor::White);
	return Layer + 2;
}

Rml::Element* FNativeWebUIInspector::FindElementAt(FVector2f ScreenPosition, FNativeWebUIInspectable*& OutView,
	const FNativeWebUIInspectable* OnlyView)
{
	OutView = nullptr;
	Rml::Element* Best = nullptr;
	float BestArea = TNumericLimits<float>::Max();
	for (FNativeWebUIInspectable* View : GViews)
	{
		Rml::ElementDocument* Document = View->GetInspectedDocument();
		const FGeometry& Geometry = View->PaintGeometry;
		if (!Document || (OnlyView && View != OnlyView) || GFrameCounter > View->PaintFrame + RecentFrames
			|| !Geometry.IsUnderLocation(FVector2D(ScreenPosition)))
		{
			continue;
		}
		const FVector2f Local = Geometry.AbsoluteToLocal(ScreenPosition) * Geometry.Scale;
		Rml::Element* Found = FindIn(Document, Rml::Vector2f(Local.X, Local.Y));
		if (!Found)
		{
			continue;
		}
		// Where widgets overlap, the smallest element is most likely the one meant.
		const Rml::Vector2f Size = Found->GetBox().GetSize(Rml::BoxArea::Border);
		if (Size.x * Size.y < BestArea)
		{
			BestArea = Size.x * Size.y;
			Best = Found;
			OutView = View;
		}
	}
	return Best;
}

void FNativeWebUIInspector::StartPicking(TFunction<void(FNativeWebUIInspectable*, Rml::Element*)> OnPicked)
{
	StopPicking();
	if (FSlateApplication::IsInitialized())
	{
		GPicker = ::MakeShared<FPicker>(MoveTemp(OnPicked));
		FSlateApplication::Get().RegisterInputPreProcessor(GPicker, 0);
	}
}

void FNativeWebUIInspector::StopPicking()
{
	if (GPicker && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(GPicker);
	}
	GPicker.Reset();
}

bool FNativeWebUIInspector::IsPicking()
{
	return GPicker.IsValid();
}

void FNativeWebUIInspector::OnModuleShutdown()
{
	StopPicking();
	if (FSlateApplication::IsInitialized())
	{
		if (const TSharedPtr<SDockTab> Tab = FGlobalTabmanager::Get()->FindExistingLiveTab(FTabId(TabName)))
		{
			Tab->RequestCloseTab();
		}
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);
	}
}

void FNativeWebUIInspector::OnRuntimeShutdown()
{
	StopPicking();
	SetHighlight(nullptr, nullptr);
	OnShutdown.Broadcast();
}

#undef LOCTEXT_NAMESPACE

#endif
