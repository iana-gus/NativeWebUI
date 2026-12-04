// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWebUIWidget.h"
#include "SNativeWebUI.h"
#include "Widgets/SWindow.h"

namespace
{
	const TCHAR* Page = TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 20px; background-color: #102030; }
		#row { display: flex; width: 400px; height: 100px; }
		#a { flex: 1; background-color: #ff0000; }
		#b { flex: 3; background-color: #00ff0080; }
		#text { display: block; color: #ffffff; }
		#clip { display: block; width: 50px; height: 20px; overflow: hidden; }
		#wide { display: block; width: 200px; height: 20px; background-color: #0000ff; }
		#round { position: absolute; left: 300px; top: 120px; width: 60px; height: 60px; border-radius: 20px; background-color: #ffffff; }
		</style></head><body>
		<div id="row"><div id="a"/><div id="b"/></div><div id="text">Hello</div><div id="clip"><div id="wide"/></div><div id="round"/>
		</body></rml>)");

	FGeometry MakePageGeometry()
	{
		return FGeometry::MakeRoot(FVector2f(400, 200), FSlateLayoutTransform());
	}

	FPointerEvent MakePointerEvent(FVector2f Position)
	{
		return FPointerEvent(0, Position, Position, TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUILayoutTest, "NativeWebUI.Layout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUILayoutTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	TestTrue(TEXT("Markup loads"), Widget->LoadMarkup(Page));
	Widget->Tick(MakePageGeometry(), 0, 0);

	const TOptional<FBox2f> A = Widget->GetElementBounds(TEXT("a"));
	const TOptional<FBox2f> B = Widget->GetElementBounds(TEXT("b"));
	if (!TestTrue(TEXT("Elements exist"), A && B))
	{
		return false;
	}
	TestEqual(TEXT("flex: 1 takes a quarter"), A->Max.X, 100.0f);
	TestEqual(TEXT("flex: 3 takes the rest"), B->GetSize().X, 300.0f);
	TestFalse(TEXT("Unknown ids are reported"), Widget->SetElementText(TEXT("missing"), TEXT("x")));
	return true;
}

/** Values set after loading reach text, styles and lists, and typing into a field changes its value. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIDataTest, "NativeWebUI.Data",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIDataTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 20px; }
		div, input { display: block; height: 20px; }
		input { width: 200px; }
		</style></head><body>
		<input id="name" type="text" data-value="player" value="Ann"/>
		<input type="checkbox" data-checked="ready" checked=""/>
		<div id="health">{{health}} HP</div><div id="bar" data-style-width="health + 'px'"/>
		<div id="list"><p data-for="item : items">{{item.itemName}} x{{item.Count}};</p></div><div id="size">{{items.size}}</div>
		<div id="literal"/>
		</body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);

	const auto SetItems = [&](int32 Num) {
		TArray<TSharedPtr<FJsonValue>> Items;
		for (int32 Index = 1; Index <= Num; ++Index)
		{
			TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
			Item->SetStringField(TEXT("item Name"), FString::Printf(TEXT("Potion%d"), Index));
			Item->SetNumberField(TEXT("count"), Index);
			Items.Add(MakeShared<FJsonValueObject>(Item));
		}
		Widget->SetValue(TEXT("items"), MakeShared<FJsonValueArray>(Items));
		Widget->Tick(Geometry, 0, 0);
	};
	Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(75));
	SetItems(2);
	TestEqual(TEXT("Text"), Widget->GetElementMarkup(TEXT("health")), FString(TEXT("75 HP")));
	const TOptional<FBox2f> Bar = Widget->GetElementBounds(TEXT("bar"));
	TestEqual(TEXT("Style"), Bar ? Bar->GetSize().X : 0.0f, 75.0f);
	TestTrue(TEXT("List"), Widget->GetElementMarkup(TEXT("list")).Contains(TEXT("Potion1 x1;")));
	TestTrue(TEXT("List end"), Widget->GetElementMarkup(TEXT("list")).Contains(TEXT("Potion2 x2;")));
	TestEqual(TEXT("List size"), Widget->GetElementMarkup(TEXT("size")), FString(TEXT("2")));

	SetItems(1);
	TestFalse(TEXT("Removed item"), Widget->GetElementMarkup(TEXT("list")).Contains(TEXT("Potion2")));
	Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(72.5f));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Changed text"), Widget->GetElementMarkup(TEXT("health")), FString(TEXT("72.5 HP")));

	const auto GetText = [&](const TCHAR* Name) {
		const TSharedPtr<FJsonValue> Value = Widget->GetValue(Name);
		return Value ? Value->AsString() : FString();
	};
	TestEqual(TEXT("Initial field value"), GetText(TEXT("player")), FString(TEXT("Ann")));
	TestEqual(TEXT("Initial checkbox value"), GetText(TEXT("ready")), FString(TEXT("true")));
	const FPointerEvent Event = MakePointerEvent(FVector2f(150, 10));
	Widget->OnMouseButtonDown(Geometry, Event);
	Widget->OnMouseButtonUp(Geometry, Event);
	Widget->OnKeyChar(Geometry, FCharacterEvent(TEXT('a'), FModifierKeysState(), 0, false));
	TestEqual(TEXT("Typed field value"), GetText(TEXT("player")), FString(TEXT("Anna")));

	Widget->SetElementText(TEXT("literal"), TEXT("{{health}} <b>"));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Plain text is not evaluated"), Widget->GetElementMarkup(TEXT("literal")), FString(TEXT("{{health}} &lt;b&gt;")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIClickTest, "NativeWebUI.Click",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIClickTest::RunTest(const FString&)
{
	FString Clicked;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI).OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; });
	Widget->LoadMarkup(Page);
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);

	const FPointerEvent Event = MakePointerEvent(FVector2f(250, 50));
	TestTrue(TEXT("Press is handled"), Widget->OnMouseButtonDown(Geometry, Event).IsEventHandled());
	Widget->OnMouseButtonUp(Geometry, Event);
	TestEqual(TEXT("Clicked element"), Clicked, FString(TEXT("b")));
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIStyleReloadTest, "NativeWebUI.StyleReload",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIStyleReloadTest::RunTest(const FString&)
{
	const FString StyleFile = FPaths::ProjectSavedDir() / TEXT("NativeWebUI/StyleReload.rcss");
	const auto GetWidthWithStyle = [&](const TCHAR* Style) {
		FFileHelper::SaveStringToFile(Style, *StyleFile);
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		Widget->LoadMarkup(TEXT("<rml><head><link type=\"text/rcss\" href=\"../Saved/NativeWebUI/StyleReload.rcss\"/></head>")
			TEXT("<body><div id=\"box\"/></body></rml>"));
		Widget->Tick(MakePageGeometry(), 0, 0);
		const TOptional<FBox2f> Bounds = Widget->GetElementBounds(TEXT("box"));
		return Bounds ? Bounds->GetSize().X : 0.0f;
	};
	TestEqual(TEXT("Original style"), GetWidthWithStyle(TEXT("#box { display: block; width: 100px; height: 10px; }")), 100.0f);
	TestEqual(TEXT("Edited style"), GetWidthWithStyle(TEXT("#box { display: block; width: 200px; height: 10px; }")), 200.0f);
	IFileManager::Get().Delete(*StyleFile);
	return true;
}

/** A style made from a value that is not set warns in the game, but not in the designer, where nothing can set it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIPreviewTest, "NativeWebUI.Preview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIPreviewTest::RunTest(const FString&)
{
	const FString File = FPaths::ProjectSavedDir() / TEXT("NativeWebUI/Preview.rml");
	FFileHelper::SaveStringToFile(TEXT("<rml><body><div id=\"bar\" data-style-width=\"health + '%'\"/></body></rml>"), *File);
	AddExpectedMessagePlain(TEXT("width: %;"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	for (const EWidgetDesignFlags Flags : { EWidgetDesignFlags::Designing, EWidgetDesignFlags::None })
	{
		UNativeWebUIWidget* Widget = NewObject<UNativeWebUIWidget>();
		Widget->SetDesignerFlags(Flags);
		Widget->DocumentPath = TEXT("../Saved/NativeWebUI/Preview.rml");
		const TSharedRef<SWidget> Slate = Widget->TakeWidget();
		TestTrue(TEXT("Document loaded"), StaticCastSharedRef<SNativeWebUI>(Slate)->GetElementBounds(TEXT("bar")).IsSet());
	}
	IFileManager::Get().Delete(*File);
	return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIScriptTest, "NativeWebUI.Script",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIScriptTest::RunTest(const FString&)
{
	AddExpectedErrorPlain(TEXT("Error: thrown"), EAutomationExpectedErrorFlags::Contains, 1);
	AddExpectedErrorPlain(TEXT("Unhandled promise rejection: Error: rejected"), EAutomationExpectedErrorFlags::Contains, 1);
	AddExpectedErrorPlain(TEXT("An element cannot contain itself"), EAutomationExpectedErrorFlags::Contains, 1);

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body, div { display: block; font-family: Roboto; } #button { width: 100px; height: 50px; }
		</style><script>
		const root = ui.getElementById("root");
		const add = (id, parent, text) => {
			const element = ui.createElement("div");
			element.setAttribute("id", id);
			const label = ui.createText(text);
			element.insertBefore(label, null);
			parent.insertBefore(element, null);
			return { element, label };
		};
		const button = add("button", root, "");
		const result = add("result", root, "waiting");
		const log = [];

		// Removing the clicked element must be safe, and promises must settle before the next event.
		button.element.addEventListener("click", event => {
			log.push(event.type, event.button);
			Promise.resolve().then(() => { button.element.remove(); log.push("removed"); result.label.setText(log.join(" ")); });
		});

		const timer = setInterval(() => { clearInterval(timer); add("timed", root, "done"); }, 0);
		clearTimeout(setTimeout(() => add("cleared", root, ""), 0));
		Promise.reject(new Error("rejected"));
		(async () => { try { await Promise.reject(new Error("handled")); } catch { } })();
		try { root.insertBefore(root, null); } catch (error) { console.error(error.message); }
		ui.createElement("div"); // Never added to the document.
		throw new Error("thrown");
		</script></head><body><div id="root"/></body></rml>)"));
	TestEqual(TEXT("Elements exist as soon as the document has loaded"), Widget->GetElementMarkup(TEXT("result")), FString(TEXT("waiting")));

	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Timer ran"), Widget->GetElementMarkup(TEXT("timed")), FString(TEXT("done")));
	TestFalse(TEXT("Cleared timer did not run"), Widget->GetElementBounds(TEXT("cleared")).IsSet());

	Widget->OnMouseButtonDown(Geometry, MakePointerEvent(FVector2f(50, 25)));
	Widget->OnMouseButtonUp(Geometry, MakePointerEvent(FVector2f(50, 25)));
	TestEqual(TEXT("Click handled"), Widget->GetElementMarkup(TEXT("result")), FString(TEXT("click 0 removed")));
	TestFalse(TEXT("Button removed"), Widget->GetElementBounds(TEXT("button")).IsSet());
	Widget->Tick(Geometry, 0, 0);
	return true;
}

/** A script reads a value, answers with an event, and the handler closes the widget. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIScriptEventTest, "NativeWebUI.ScriptEvent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIScriptEventTest::RunTest(const FString&)
{
	TArray<FString> Events;
	TSharedPtr<SNativeWebUI> Widget = SNew(SNativeWebUI).OnUIEvent_Lambda([&](const FString& Name) {
		Events.Add(Name);
		if (Name == TEXT("answer"))
		{
			TestEqual(TEXT("Event value"), Widget->GetValue(Name)->AsObject()->GetNumberField(TEXT("doubled")), 42.0);
			Widget.Reset();
		}
	});
	Widget->LoadMarkup(TEXT(R"(<rml><head><script>
		ui.sendEvent("loaded", "[]");
		ui.document.addEventListener("valuechange", () => {
			const json = ui.getValue("question");
			if (json) {
				ui.sendEvent("answer", JSON.stringify([{ doubled: JSON.parse(json)[0] * 2 }]));
			}
		});
		</script></head><body/></rml>)"));
	TestTrue(TEXT("Events wait for the next tick"), Events.IsEmpty());
	Widget->SetValue(TEXT("question"), MakeShared<FJsonValueNumber>(21));
	Widget->Tick(MakePageGeometry(), 0, 0);
	Widget->Tick(MakePageGeometry(), 0, 0);
	TestEqual(TEXT("Events"), FString::Join(Events, TEXT(",")), FString(TEXT("loaded,answer")));
	TestFalse(TEXT("Widget closed"), Widget.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIRenderTest, "NativeWebUI.Render",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIRenderTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(Page);
	TSharedRef<SWindow> Window = SNew(SWindow)
		.ClientSize(FVector2D(400, 200)).AdjustInitialSizeAndPositionForDPIScale(false).CreateTitleBar(false)
		.FocusWhenFirstShown(false)[Widget];
	FSlateApplication::Get().AddWindow(Window);

	TArray<FColor> Pixels;
	FIntVector Size;
	FSlateApplication::Get().TakeScreenshot(Widget, Pixels, Size); // The first frame uploads textures.
	const bool bCaptured = FSlateApplication::Get().TakeScreenshot(Widget, Pixels, Size);
	FSlateApplication::Get().DestroyWindowImmediately(Window);
	if (!TestTrue(TEXT("Screenshot taken"), bCaptured && Size.X >= 400 && Size.Y >= 200))
	{
		return false;
	}

	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}
	FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/RenderTest.png")), FImageView(Pixels.GetData(), Size.X, Size.Y));

	const auto Expect = [&](const TCHAR* What, int32 X, int32 Y, FColor Color) {
		const FColor Actual = Pixels[Y * Size.X + X];
		const bool bMatches = FMath::Abs(Actual.R - Color.R) <= 3 && FMath::Abs(Actual.G - Color.G) <= 3 && FMath::Abs(Actual.B - Color.B) <= 3;
		TestTrue(FString::Printf(TEXT("%s: expected %s, got %s"), What, *Color.ToString(), *Actual.ToString()), bMatches);
	};
	Expect(TEXT("Opaque colour"), 50, 50, FColor(255, 0, 0));
	Expect(TEXT("Background"), 300, 180, FColor(0x10, 0x20, 0x30));
	// Browsers blend in sRGB: half of #00ff00 over #102030.
	Expect(TEXT("Translucent colour"), 250, 50, FColor(8, 144, 24));

	const TOptional<FBox2f> Text = Widget->GetElementBounds(TEXT("text"));
	int32 Brightest = 0;
	for (int32 Y = Text->Min.Y; Y < Text->Max.Y; ++Y)
	{
		for (int32 X = 0; X < 60; ++X)
		{
			Brightest = FMath::Max<int32>(Brightest, Pixels[Y * Size.X + X].R);
		}
	}
	TestTrue(TEXT("Text is drawn in white"), Brightest > 240);

	const int32 ClipY = Widget->GetElementBounds(TEXT("clip"))->GetCenter().Y;
	Expect(TEXT("Inside overflow: hidden"), 25, ClipY, FColor(0, 0, 255));
	Expect(TEXT("Outside overflow: hidden"), 100, ClipY, FColor(0x10, 0x20, 0x30));

	int32 NumBlended = 0;
	for (int32 Y = 120; Y < 140; ++Y)
	{
		for (int32 X = 300; X < 320; ++X)
		{
			const uint8 Red = Pixels[Y * Size.X + X].R;
			NumBlended += Red > 0x30 && Red < 0xe0;
		}
	}
	TestTrue(FString::Printf(TEXT("Rounded corner is smooth (%d blended pixels)"), NumBlended), NumBlended >= 10);
	Expect(TEXT("Inside a rounded box's straight edge"), 300, 150, FColor::White);
	Expect(TEXT("Outside a rounded box's straight edge"), 299, 150, FColor(0x10, 0x20, 0x30));
	return true;
}

#endif
