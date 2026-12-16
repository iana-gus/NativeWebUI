// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

// Draws the README's screenshots from the screens in Plugins/NativeWebUI/Content/Showcase, and checks that they show what they should.
// The images are written to Saved/NativeWebUI/Showcase. See CONTRIBUTING.md for how they reach docs/images.

#include "Misc/AutomationTest.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "NativeWebUIInspector.h"
#include "NativeWebUIMaterial.h"
#include "NativeWebUIRuntime.h"
#include "RmlUiIncludes.h"
#include "SNativeWebUI.h"
#include "SNativeWebUIInspector.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"

namespace
{
	/** The screens are laid out at 1280 by 720 and drawn at this scale, so the pictures are 1920 by 1080, the size Fab's gallery needs. */
	constexpr float ShowcaseScale = 1.5f;

	/**
	 * Shows a widget, laid out at the given size and drawn at ShowcaseScale, until its fonts, images and materials are drawn, and
	 * saves the picture.
	 */
	class FShowcaseWindow
	{
	public:
		FShowcaseWindow(const TSharedRef<SWidget>& InContent, FVector2D Size)
			: Content(SNew(SDPIScaler).DPIScale(ShowcaseScale)[InContent])
		{
			// Without SaneWindowPlacement(false), Slate shrinks a window larger than the screen.
			Window = SNew(SWindow).ClientSize(Size * ShowcaseScale).SaneWindowPlacement(false).ScreenPosition(FVector2D::ZeroVector).AdjustInitialSizeAndPositionForDPIScale(false).CreateTitleBar(false)
				.FocusWhenFirstShown(false)[Content];
			FSlateApplication::Get().AddWindow(Window.ToSharedRef());
		}

		~FShowcaseWindow() { FSlateApplication::Get().DestroyWindowImmediately(Window.ToSharedRef()); }

		/** Returns false if the picture could not be taken. */
		bool Capture(const TCHAR* Name, int32 Frames = 3)
		{
			TArray<FColor> Pixels;
			FIntVector Size = FIntVector::ZeroValue;
			bool bCaptured = false;
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				bCaptured = FSlateApplication::Get().TakeScreenshot(Content, Pixels, Size);
				// Between frames, a ticker draws the materials that the frame showed.
				FNativeWebUIRuntime::Get()->GetMaterials().Draw();
			}
			if (!bCaptured || Pixels.Num() != Size.X * Size.Y)
			{
				return false;
			}
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			return FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/Showcase") / Name),
				FImageView(Pixels.GetData(), Size.X, Size.Y));
		}

	private:
		TSharedRef<SWidget> Content;
		TSharedPtr<SWindow> Window;
	};

	TSharedRef<FJsonValue> MakeItem(const TCHAR* Name, const TCHAR* Rarity, int32 Count, int32 Damage, int32 Durability, int32 Price,
		const TCHAR* Description = TEXT(""))
	{
		TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
		Item->SetStringField(TEXT("name"), Name);
		Item->SetStringField(TEXT("rarity"), Rarity);
		Item->SetNumberField(TEXT("count"), Count);
		Item->SetNumberField(TEXT("damage"), Damage);
		Item->SetNumberField(TEXT("durability"), Durability);
		Item->SetNumberField(TEXT("price"), Price);
		Item->SetStringField(TEXT("description"), Description);
		return MakeShared<FJsonValueObject>(Item);
	}

	TSharedRef<FJsonValue> MakeStat(const TCHAR* Name, int32 Value, int32 Max)
	{
		TSharedRef<FJsonObject> Stat = MakeShared<FJsonObject>();
		Stat->SetStringField(TEXT("name"), Name);
		Stat->SetNumberField(TEXT("value"), Value);
		Stat->SetNumberField(TEXT("max"), Max);
		return MakeShared<FJsonValueObject>(Stat);
	}

	/** The values a game would set for the inventory screen. */
	void SetInventoryValues(SNativeWebUI& Widget)
	{
		Widget.SetValue(TEXT("gold"), MakeShared<FJsonValueNumber>(1240));
		Widget.SetValue(TEXT("selected"), MakeShared<FJsonValueNumber>(2));
		Widget.SetValue(TEXT("stats"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
			MakeStat(TEXT("Health"), 18, 100), MakeStat(TEXT("Stamina"), 74, 100), MakeStat(TEXT("Mana"), 40, 60),
			MakeStat(TEXT("Carry weight"), 31, 45) }));
		Widget.SetValue(TEXT("items"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
			MakeItem(TEXT("Iron sword"), TEXT("common"), 1, 12, 64, 40),
			MakeItem(TEXT("Frost bow"), TEXT("rare"), 1, 21, 88, 310),
			MakeItem(TEXT("Emberheart"), TEXT("legendary"), 1, 48, 97, 4200,
				TEXT("A blade forged in the last fire of the old kingdom. Burns what it strikes.")),
			MakeItem(TEXT("Healing draught"), TEXT("common"), 6, 0, 100, 15),
			MakeItem(TEXT("Rune of warding"), TEXT("epic"), 2, 0, 100, 900),
			MakeItem(TEXT("Cracked shield"), TEXT("rare"), 1, 0, 0, 5),
			MakeItem(TEXT("Arrows"), TEXT("common"), 48, 3, 100, 1),
			MakeItem(TEXT("Moonstone"), TEXT("epic"), 3, 0, 100, 650),
			MakeItem(TEXT("Lockpick"), TEXT("common"), 9, 0, 100, 2),
			MakeItem(TEXT("Map fragment"), TEXT("rare"), 1, 0, 100, 120) }));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIShowcaseTest, "NativeWebUI.Showcase",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIShowcaseTest::RunTest(const FString&)
{
	const FVector2D ScreenSize(1280, 720);
	for (const TCHAR* Screen : { TEXT("Styles"), TEXT("Inventory"), TEXT("Settings"), TEXT("Languages"), TEXT("Thumbnail") })
	{
		const bool bIsInventory = FCString::Strcmp(Screen, TEXT("Inventory")) == 0;
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		if (bIsInventory)
		{
			SetInventoryValues(*Widget);
		}
		if (!TestTrue(FString::Printf(TEXT("%s loads"), Screen), Widget->LoadDocument(FString::Printf(TEXT("/NativeWebUI/Showcase/%s.rml"), Screen))))
		{
			continue;
		}
		FShowcaseWindow Window(Widget, ScreenSize);
		TestTrue(FString::Printf(TEXT("%s is drawn"), Screen), Window.Capture(*FString::Printf(TEXT("%s.png"), Screen)));
		if (bIsInventory)
		{
			TestTrue(TEXT("The details show the selected item"), Widget->GetElementMarkup(TEXT("details")).Contains(TEXT("Emberheart")));
			const TOptional<FBox2f> Details = Widget->GetElementBounds(TEXT("details"));
			TestTrue(TEXT("The details are laid out"), Details.IsSet() && Details->GetSize().X > 200);
		}
	}

#if WITH_NATIVEWEBUI_INSPECTOR
	// The inspector beside the inventory, with the legendary item selected and highlighted in the game.
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	SetInventoryValues(*Widget);
	Widget->LoadDocument(TEXT("/NativeWebUI/Showcase/Inventory.rml"));
	TSharedRef<SNativeWebUIInspector> Inspector = SNew(SNativeWebUIInspector);
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(ScreenSize.X).HeightOverride(ScreenSize.Y)[Widget]]
		+ SHorizontalBox::Slot().FillWidth(1)[Inspector];
	FShowcaseWindow Window(Row, FVector2D(1920, 720));
	// The first frames register the view with the inspector.
	Window.Capture(TEXT("Inspector.png"));
	FNativeWebUIInspectable* const* Found = FNativeWebUIInspector::GetViews().FindByPredicate([](const FNativeWebUIInspectable* View) {
		Rml::ElementDocument* Document = View->GetInspectedDocument();
		return Document && Document->GetElementById("details");
	});
	if (TestNotNull(TEXT("The inspector lists the inventory"), Found))
	{
		Rml::ElementList Legendary;
		(*Found)->GetInspectedDocument()->GetElementsByClassName(Legendary, "legendary");
		if (TestFalse(TEXT("The legendary item has its class"), Legendary.empty()))
		{
			Inspector->Select(*Found, Legendary[0]);
			FNativeWebUIInspector::SetHighlight(*Found, Legendary[0]);
			TestTrue(TEXT("The inspector is drawn"), Window.Capture(TEXT("Inspector.png"), 4));
			FNativeWebUIInspector::SetHighlight(nullptr, nullptr);
		}
	}
#endif
	return true;
}
