// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GenericPlatform/ICursor.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NativeWebUIBenchmark.h"
#include "NativeWebUIBinding.h"
#include "NativeWebUICanvas.h"
#include "NativeWebUIInputConfig.h"
#include "NativeWebUISettings.h"
#include "UObject/CoreRedirects.h"
#include "NativeWebUIInputSubsystem.h"
#include "NativeWebUIInspector.h"
#include "NativeWebUIMaterial.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"
#include "NativeWebUITextInput.h"
#include "NativeWebUIWidget.h"
#include "SNativeWebUI.h"
#include "SNativeWebUIInspector.h"
#include "Types/NavigationMetaData.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"

#if WITH_EDITOR
#include "Framework/Docking/TabManager.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#endif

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
	TestFalse(TEXT("Unknown ids are reported"), Widget->SetElementText(TEXT("missing"), INVTEXT("x")));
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

	Widget->SetElementText(TEXT("literal"), INVTEXT("{{health}} <b>"));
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

/**
 * A hidden cursor hovers nothing. While the player uses a gamepad, CommonUI hides the cursor and moves it to the middle of the focused
 * page, which is no element the player chose. A button pressed there still clicks, and the wheel, which CommonUI's right stick sends
 * to the middle of a widget, still scrolls what is under it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIHiddenCursorTest, "NativeWebUI.HiddenCursor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIHiddenCursorTest::RunTest(const FString&)
{
	const TSharedPtr<FSlateUser> User = FSlateApplication::Get().GetUser(0);
	const TSharedPtr<ICursor> Cursor = FSlateApplication::Get().GetPlatformCursor();
	if (!TestTrue(TEXT("The first user has the platform's cursor"), User && Cursor && !User->IsVirtualUser()))
	{
		return false;
	}
	// Shows the cursor again afterwards. Slate then asks the widgets under it for its shape.
	const EMouseCursor::Type TypeBefore = Cursor->GetType();
	ON_SCOPE_EXIT
	{
		User->SetCursorVisibility(true);
		Cursor->SetType(TypeBefore);
	};
	// Hiding the cursor gives it no shape. A shown cursor gets one when Slate next asks the widgets under it, which the test does itself.
	const auto ShowCursor = [&](bool bShow) {
		User->SetCursorVisibility(bShow);
		if (bShow)
		{
			Cursor->SetType(EMouseCursor::Default);
		}
	};

	FString Clicked;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI).OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; });
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; }
		#target { display: block; width: 200px; height: 80px; }
		#target:hover { width: 300px; }
		#list { display: block; width: 200px; height: 100px; overflow-y: auto; }
		#list div { display: block; height: 60px; }
		</style></head><body><div id="target"/><div id="list"><div id="first"/><div/><div/><div/></div></body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);
	// The hover style widens the element.
	const auto Width = [&] {
		Widget->Tick(Geometry, 0, 0);
		const TOptional<FBox2f> Bounds = Widget->GetElementBounds(TEXT("target"));
		return Bounds ? Bounds->GetSize().X : 0.f;
	};
	const FPointerEvent OverTarget = MakePointerEvent(FVector2f(100, 40));

	ShowCursor(true);
	TestTrue(TEXT("The cursor shows"), User->IsCursorVisible());
	Widget->OnMouseEnter(Geometry, OverTarget);
	TestTrue(TEXT("A cursor that shows hovers"), Widget->OnMouseMove(Geometry, OverTarget).IsEventHandled());
	TestEqual(TEXT("and the hovered element has its hover style"), Width(), 300.f);

	ShowCursor(false);
	TestFalse(TEXT("The cursor is hidden"), User->IsCursorVisible());
	TestEqual(TEXT("Hiding the cursor ends the hover"), Width(), 200.f);
	TestFalse(TEXT("A hidden cursor's moves go to the game"), Widget->OnMouseMove(Geometry, OverTarget).IsEventHandled());
	TestEqual(TEXT("and hover nothing"), Width(), 200.f);

	Widget->OnMouseButtonDown(Geometry, OverTarget);
	Widget->OnMouseButtonUp(Geometry, OverTarget);
	TestEqual(TEXT("A button pressed under a hidden cursor clicks there"), Clicked, FString(TEXT("target")));
	TestEqual(TEXT("and leaves no hover"), Width(), 200.f);

	const TOptional<FBox2f> FirstBefore = Widget->GetElementBounds(TEXT("first"));
	const FPointerEvent Wheel(0, FVector2f(100, 130), FVector2f(100, 130), TSet<FKey>(), EKeys::MouseWheelAxis, -3.f, FModifierKeysState());
	TestTrue(TEXT("The wheel under a hidden cursor is the document's"), Widget->OnMouseWheel(Geometry, Wheel).IsEventHandled());
	for (int32 Frame = 0; Frame < 20; ++Frame)
	{
		FPlatformProcess::Sleep(0.02f);
		Widget->Tick(Geometry, 0, 0);
	}
	const TOptional<FBox2f> FirstAfter = Widget->GetElementBounds(TEXT("first"));
	TestTrue(TEXT("and scrolls the list under it"), FirstBefore && FirstAfter && FirstAfter->Min.Y < FirstBefore->Min.Y - 10.f);

	ShowCursor(true);
	TestTrue(TEXT("Once the cursor shows again, it hovers"), Widget->OnMouseMove(Geometry, OverTarget).IsEventHandled());
	TestEqual(TEXT("and the hover style returns"), Width(), 300.f);
	Widget->OnMouseLeave(OverTarget);
	return true;
}

/**
 * The element that a document's scripts or autofocus select while it loads is scrolled into view at the widget's size. A widget loads
 * its document before it has a size, and a list laid out that small would open scrolled down.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIScrollToSelectionTest, "NativeWebUI.ScrollToSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIScrollToSelectionTest::RunTest(const FString&)
{
	// Ten items 40 pixels high, in a list half as high as the page: 100 pixels. Returns the selected item's top in the list.
	const auto Load = [](int32 Selected, bool bAutofocus) {
		FString Items;
		for (int32 Index = 0; Index < 10; ++Index)
		{
			Items += FString::Printf(TEXT("<div id=\"item%d\"%s/>"), Index, bAutofocus && Index == Selected ? TEXT(" autofocus=\"\"") : TEXT(""));
		}
		const FString Script = bAutofocus ? FString() : FString::Printf(TEXT("<script>ui.getElementById(\"item%d\").focus();</script>"), Selected);
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		Widget->LoadMarkup(FString::Printf(TEXT(R"(<rml><head><style>
			body { width: 100%%; height: 100%%; }
			#list { display: block; height: 50%%; overflow-y: auto; }
			#list div { display: block; height: 40px; tab-index: auto; }
			</style>%s</head><body><div id="list">%s</div></body></rml>)"), *Script, *Items));
		Widget->Tick(MakePageGeometry(), 0, 0);
		const TOptional<FBox2f> List = Widget->GetElementBounds(TEXT("list"));
		const TOptional<FBox2f> Item = Widget->GetElementBounds(FString::Printf(TEXT("item%d"), Selected));
		return List && Item ? Item->Min.Y - List->Min.Y : -1000.f;
	};
	TestEqual(TEXT("A list whose first item a script selects opens at its top"), Load(0, false), 0.f);
	TestEqual(TEXT("and so does one whose first item has autofocus"), Load(0, true), 0.f);
	TestEqual(TEXT("A selection further down is scrolled into view, at the list's bottom"), Load(8, false), 60.f);
	TestEqual(TEXT("and so is one with autofocus"), Load(8, true), 60.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUINavigationTest, "NativeWebUI.Navigation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUINavigationTest::RunTest(const FString&)
{
	FString Clicked;
	TArray<FString> Events;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI)
		.OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; })
		.OnUIEvent_Lambda([&](const FString& Name) { Events.Add(Name); });
	Widget->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
		<style>button, input { display: block; }</style>
		<script>
			ui.getElementById("menu").addEventListener("cancel", () => ui.sendEvent("back", "[]"));
			ui.getElementById("menu").addEventListener("nextTab", () => ui.sendEvent("menuTab", "[]"));
			ui.document.addEventListener("nexttab", () => ui.sendEvent("documentTab", "[]"));
		</script>
		</head><body>
		<button id="first" autofocus="">First</button>
		<button id="second">Second</button>
		<div id="menu"><button id="third">Third</button></div>
		<input id="name" type="text"/>
		</body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);

	const auto Navigate = [&](EUINavigation Direction, ENavigationGenesis Genesis = ENavigationGenesis::Controller) {
		return Widget->OnNavigation(Geometry, FNavigationEvent(FModifierKeysState(), 0, Direction, Genesis)).GetBoundaryRule();
	};
	const auto Press = [&](const FKey& Key) { return Widget->OnKeyDown(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)).IsEventHandled(); };

	TestEqual(TEXT("A gamepad moves the selection"), Navigate(EUINavigation::Down), EUINavigationRule::Stop);
	TestTrue(TEXT("The accept button is used"), Press(EKeys::Virtual_Gamepad_Accept.GetVirtualKey()));
	TestEqual(TEXT("The accept button clicks the selected button"), Clicked, FString(TEXT("second")));
	TestEqual(TEXT("Arrow keys are left to the navigation rules once the document has had them"),
		Navigate(EUINavigation::Down, ENavigationGenesis::Keyboard), EUINavigationRule::Escape);
	TestFalse(TEXT("Back without a listener is left to the game"), Press(EKeys::Virtual_Gamepad_Back.GetVirtualKey()));

	Navigate(EUINavigation::Down);
	TestFalse(TEXT("A held back key does not go back again"),
		Widget->OnKeyDown(Geometry, FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, true, 0, 0)).IsEventHandled());
	TestTrue(TEXT("Back with a listener is used"), Press(EKeys::Escape));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Back sends cancel"), FString::Join(Events, TEXT(",")), FString(TEXT("back")));

	Navigate(EUINavigation::Down);
	TestEqual(TEXT("Nothing below the last field: the navigation rules decide"), Navigate(EUINavigation::Down), EUINavigationRule::Escape);
	TestEqual(TEXT("A gamepad leaves a text field"), Navigate(EUINavigation::Up), EUINavigationRule::Stop);
	Press(EKeys::Virtual_Gamepad_Accept.GetVirtualKey());
	TestEqual(TEXT("Up from the text field"), Clicked, FString(TEXT("third")));

	Events.Reset();
	TestTrue(TEXT("Game event received"), Widget->SendEvent(TEXT("NextTab")));
	TestFalse(TEXT("Game event without a listener"), Widget->SendEvent(TEXT("previousTab")));
	Navigate(EUINavigation::Up);
	TestTrue(TEXT("Game event outside the menu received"), Widget->SendEvent(TEXT("nextTab")));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Only the innermost listener receives a game event"), FString::Join(Events, TEXT(",")), FString(TEXT("menuTab,documentTab")));
	return true;
}

/**
 * The widget reports the element that the selection or the mouse reaches, with the reason: the document selecting it as it loads, the
 * keys, the gamepad, a script, or the mouse really moving onto it. A list scrolling under a resting mouse, moving within an element,
 * a click on the element the mouse is on, elements that cannot be selected, and a hidden cursor report nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIElementFocusedTest, "NativeWebUI.ElementFocused",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIElementFocusedTest::RunTest(const FString&)
{
	const TSharedPtr<FSlateUser> User = FSlateApplication::Get().GetUser(0);
	const TSharedPtr<ICursor> Cursor = FSlateApplication::Get().GetPlatformCursor();
	if (!TestTrue(TEXT("The first user has the platform's cursor"), User && Cursor && !User->IsVirtualUser()))
	{
		return false;
	}
	// The mouse only counts while the cursor shows. Shows it afterwards, as the cursor test does.
	const EMouseCursor::Type TypeBefore = Cursor->GetType();
	ON_SCOPE_EXIT
	{
		User->SetCursorVisibility(true);
		Cursor->SetType(TypeBefore);
	};
	const auto ShowCursor = [&](bool bShow) {
		User->SetCursorVisibility(bShow);
		if (bShow)
		{
			Cursor->SetType(EMouseCursor::Default);
		}
	};
	ShowCursor(true);

	TArray<FString> Reports;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI).OnElementFocused_Lambda([&](const FString& Id, ENativeWebUIFocusCause Cause) {
		Reports.Add(Id + TEXT(":") + StaticEnum<ENativeWebUIFocusCause>()->GetNameStringByValue(static_cast<int64>(Cause)));
	});
	// The list is 80 pixels high with items of 40, below the first button: 40 to 120. Navigation stays inside a scrolling list, and
	// Tab enters it.
	Widget->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/><style>
		body { width: 400px; height: 200px; }
		button { display: block; height: 40px; }
		#list { height: 80px; overflow-y: auto; }
		#panel { height: 20px; }
		.label { display: block; width: 100px; height: 40px; }
		</style><script>
			ui.document.addEventListener("pick", () => ui.getElementById("last").focus());
		</script></head><body>
		<button id="first" autofocus=""><span class="label">First</span></button>
		<div id="list"><button id="item0"/><button id="item1"/><button id="item2"/><button id="item3"/><button id="item4"/></div>
		<button id="last">Last</button>
		<div id="panel">Panel</div>
		</body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	// Delivers what happened since the last call, at the widget's tick, and returns it.
	const auto Take = [&] {
		Widget->Tick(Geometry, 0, 0);
		const FString Taken = FString::Join(Reports, TEXT(","));
		Reports.Reset();
		return Taken;
	};
	const auto Press = [&](const FKey& Key) {
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		Widget->OnKeyDown(Geometry, Event);
		Widget->OnKeyUp(Geometry, Event);
	};
	const auto Navigate = [&](EUINavigation Direction) {
		Widget->OnNavigation(Geometry, FNavigationEvent(FModifierKeysState(), 0, Direction, ENavigationGenesis::Controller));
	};
	// A mouse that moved there from a pixel to the left, and one that rests there, which Slate sends when the content under it changes.
	const auto MoveMouse = [&](float X, float Y) {
		Widget->OnMouseMove(Geometry, FPointerEvent(0, FVector2f(X, Y), FVector2f(X - 1.f, Y), TSet<FKey>(), EKeys::Invalid, 0, FModifierKeysState()));
	};
	const auto RestMouse = [&](float X, float Y) { Widget->OnMouseMove(Geometry, MakePointerEvent(FVector2f(X, Y))); };

	TestEqual(TEXT("The document selects its first button as it loads"), Take(), FString(TEXT("first:Load")));
	Press(EKeys::Down);
	TestEqual(TEXT("An arrow key moves the selection"), Take(), FString(TEXT("last:Navigation")));
	Navigate(EUINavigation::Up);
	TestEqual(TEXT("and so does the gamepad"), Take(), FString(TEXT("first:Navigation")));
	Press(EKeys::Tab);
	TestEqual(TEXT("and Tab"), Take(), FString(TEXT("item0:Navigation")));
	Widget->SendEvent(TEXT("pick"));
	TestEqual(TEXT("A script's focus()"), Take(), FString(TEXT("last:Script")));
	Press(EKeys::Down);
	TestEqual(TEXT("A key that moves nothing reports nothing"), Take(), FString());

	MoveMouse(150, 10);
	TestEqual(TEXT("The mouse moving onto a button"), Take(), FString(TEXT("first:Mouse")));
	MoveMouse(50, 20);
	TestEqual(TEXT("Moving within it, here onto its label, is not a new element"), Take(), FString());
	const FPointerEvent Click = MakePointerEvent(FVector2f(50, 20));
	Widget->OnMouseButtonDown(Geometry, Click);
	Widget->OnMouseButtonUp(Geometry, Click);
	TestEqual(TEXT("Clicking the element the mouse is on selects it, which is not reported again"), Take(), FString());
	MoveMouse(100, 170);
	TestEqual(TEXT("An element that cannot be selected reports nothing"), Take(), FString());
	MoveMouse(150, 10);
	TestEqual(TEXT("Moving back onto the button reports it again"), Take(), FString(TEXT("first:Mouse")));

	// The keys select the first items while the mouse rests on the list, and then scroll it under the mouse.
	MoveMouse(100, 50);
	TestEqual(TEXT("The mouse moving onto the list's first item"), Take(), FString(TEXT("item0:Mouse")));
	Press(EKeys::Tab);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Press(EKeys::Down);
		Widget->Tick(Geometry, 0, 0);
		RestMouse(100, 50);
	}
	TestEqual(TEXT("The list scrolling under a resting mouse reports only the selection"), Take(),
		FString(TEXT("item0:Navigation,item1:Navigation,item2:Navigation,item3:Navigation")));
	const TOptional<FBox2f> UnderMouse = Widget->GetElementBounds(TEXT("item2"));
	TestTrue(TEXT("though another item is now under the mouse"), UnderMouse && UnderMouse->IsInsideOrOn(FVector2f(100, 50)));
	MoveMouse(101, 50);
	TestEqual(TEXT("which the mouse moving reports"), Take(), FString(TEXT("item2:Mouse")));

	ShowCursor(false);
	MoveMouse(100, 140);
	TestEqual(TEXT("A hidden cursor reports nothing"), Take(), FString());
	ShowCursor(true);
	MoveMouse(101, 140);
	TestEqual(TEXT("A cursor shown again does"), Take(), FString(TEXT("last:Mouse")));
	Widget->OnMouseLeave(MakePointerEvent(FVector2f(101, 140)));
	return true;
}

namespace
{
	/**
	 * Takes every key that reaches it and cannot have focus, as the game viewport does when the player controller receives keys, in
	 * Game and UI mode or CommonUI's menu mode. Keys the document leaves go no further, so no widget above it, such as the window,
	 * turns them into navigation.
	 */
	class SNativeWebUITestKeySink final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SNativeWebUITestKeySink) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs) { ChildSlot[InArgs._Content.Widget]; }
		virtual bool SupportsKeyboardFocus() const override { return false; }
		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) override { return FReply::Handled(); }
		virtual FReply OnKeyUp(const FGeometry&, const FKeyEvent&) override { return FReply::Handled(); }
	};
}

/**
 * The D-pad moves the selection when no widget around the document can have focus, as with CommonUI's activatable widgets. Keys go
 * through Slate, as a gamepad's do. At the document's edges, the D-pad and the arrow keys follow the widget's navigation rules.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISlateNavigationTest, "NativeWebUI.SlateNavigation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUISlateNavigationTest::RunTest(const FString&)
{
	FString Clicked;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI).OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; });
	Widget->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
		<style>button { display: block; }</style></head><body>
		<button id="first" autofocus="">First</button>
		<button id="second">Second</button>
		</body></rml>)"));
	// The focus goes back here afterwards, so that later tests in a game still send keys to the game. The window never becomes the
	// active one, which would take the focus.
	const TSharedPtr<SWidget> FocusBefore = FSlateApplication::Get().GetUserFocusedWidget(0);
	TSharedPtr<SButton> Below;
	TSharedRef<SWindow> Window = SNew(SWindow)
		.ClientSize(FVector2D(400, 240)).AdjustInitialSizeAndPositionForDPIScale(false).CreateTitleBar(false).FocusWhenFirstShown(false)
		.ActivationPolicy(EWindowActivationPolicy::Never)
		[
			SNew(SNativeWebUITestKeySink)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f)[Widget]
				+ SVerticalBox::Slot().AutoHeight()[SAssignNew(Below, SButton)]
			]
		];
	// As a UMG widget's Navigation setting does.
	const TSharedRef<FNavigationMetaData> Rules = MakeShared<FNavigationMetaData>();
	Rules->SetNavigationExplicit(EUINavigation::Down, Below);
	Widget->AddMetadata(Rules);
	FSlateApplication::Get().AddWindow(Window);
	Widget->Tick(MakePageGeometry(), 0, 0);

	const auto Press = [](const FKey& Key) {
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	};
	FSlateApplication::Get().SetUserFocus(0, Widget);
	if (TestTrue(TEXT("The document has focus"), Widget->HasUserFocus(0).IsSet()))
	{
		Press(EKeys::Gamepad_DPad_Down);
		Press(EKeys::Virtual_Gamepad_Accept.GetVirtualKey());
		TestEqual(TEXT("The D-pad moves the selection"), Clicked, FString(TEXT("second")));

		Press(EKeys::Gamepad_DPad_Down);
		TestTrue(TEXT("Below the last element, the D-pad follows the navigation rules"), Below->HasUserFocus(0).IsSet());

		FSlateApplication::Get().SetUserFocus(0, Widget);
		Press(EKeys::Down);
		TestTrue(TEXT("and so does an arrow key"), Below->HasUserFocus(0).IsSet());
	}
	FSlateApplication::Get().DestroyWindowImmediately(Window);
	if (FocusBefore)
	{
		FSlateApplication::Get().SetUserFocus(0, FocusBefore);
	}
	return true;
}

/**
 * Left and right on an element styled nav-adjust: horizontal report it with the direction instead of moving the selection: the arrow
 * keys, the D-pad and the stick, and while held, as often as they move the selection elsewhere. Up and down still move the selection,
 * other elements navigate as before, and text fields keep their keys.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIElementAdjustedTest, "NativeWebUI.ElementAdjusted",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIElementAdjustedTest::RunTest(const FString&)
{
	TArray<FString> Adjusted;
	TArray<FString> Selected;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI)
		.OnElementAdjusted_Lambda([&](const FString& Id, ENativeWebUIAdjustDirection Direction) {
			Adjusted.Add(Id + TEXT(":") + StaticEnum<ENativeWebUIAdjustDirection>()->GetNameStringByValue(static_cast<int64>(Direction)));
		})
		.OnElementFocused_Lambda([&](const FString& Id, ENativeWebUIFocusCause) { Selected.Add(Id); });
	// The adjustable buttons have others to their left and right, where navigation would go. The row's buttons count how often the
	// selection moves along it.
	Widget->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/><style>
		body { width: 400px; height: 200px; }
		button, input { display: block; height: 30px; }
		.adjust { nav-adjust: horizontal; }
		.line { display: flex; }
		.line button { width: 100px; margin-right: 20px; }
		#row button { width: 20px; margin-right: 10px; }
		</style><script>
			ui.document.addEventListener("pickvolume", () => ui.getElementById("volume").focus());
			ui.document.addEventListener("pickrow", () => ui.getElementById("b0").focus());
		</script></head><body>
		<div class="line"><button id="back"/><button id="volume" class="adjust" autofocus="">Volume</button><button id="reset"/></div>
		<div id="quality" class="line"><button id="low"/><button class="adjust">Quality</button><button id="high"/></div>
		<div id="row" class="line">
			<button id="b0"/><button id="b1"/><button id="b2"/><button id="b3"/><button id="b4"/>
			<button id="b5"/><button id="b6"/><button id="b7"/><button id="b8"/><button id="b9"/>
		</div>
		<input id="name" class="adjust" type="text" data-value="player" value="Ann"/>
		</body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	// Delivers the selection's reports, at the widget's tick, and returns what was reported since the last call.
	const auto Take = [&](TArray<FString>& Reports) {
		Widget->Tick(Geometry, 0, 0);
		const FString Taken = FString::Join(Reports, TEXT(","));
		Reports.Reset();
		return Taken;
	};
	const auto Count = [&](TArray<FString>& Reports) {
		Widget->Tick(Geometry, 0, 0);
		const int32 Num = Reports.Num();
		Reports.Reset();
		return Num;
	};
	// Presses a key and holds it for as many repeats, as the platform sends them. Returns true if the widget used every press.
	const auto Press = [&](const FKey& Key, int32 Repeats = 0) {
		bool bUsed = true;
		for (int32 Index = 0; Index <= Repeats; ++Index)
		{
			bUsed &= Widget->OnKeyDown(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, Index > 0, 0, 0)).IsEventHandled();
		}
		Widget->OnKeyUp(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
		return bUsed;
	};
	const auto Navigate = [&](EUINavigation Direction) {
		return Widget->OnNavigation(Geometry, FNavigationEvent(FModifierKeysState(), 0, Direction, ENavigationGenesis::Controller)).GetBoundaryRule();
	};

	TestEqual(TEXT("The document selects the volume"), Take(Selected), FString(TEXT("volume")));
	TestTrue(TEXT("The right arrow key is used"), Press(EKeys::Right, 2));
	TestEqual(TEXT("to adjust it, again while held"), Take(Adjusted), FString(TEXT("volume:Right,volume:Right,volume:Right")));
	Press(EKeys::Left);
	TestEqual(TEXT("and so is the left one"), Take(Adjusted), FString(TEXT("volume:Left")));
	TestEqual(TEXT("The gamepad's right is used"), Navigate(EUINavigation::Right), EUINavigationRule::Stop);
	Navigate(EUINavigation::Left);
	TestEqual(TEXT("to adjust it too"), Take(Adjusted), FString(TEXT("volume:Right,volume:Left")));
	TestEqual(TEXT("The selection stays"), Take(Selected), FString());

	Navigate(EUINavigation::Down);
	TestEqual(TEXT("The gamepad's down moves the selection"), Take(Selected), FString(TEXT("quality")));
	Press(EKeys::Left);
	TestEqual(TEXT("An element without an id reports its nearest ancestor's"), Take(Adjusted), FString(TEXT("quality:Left")));
	Press(EKeys::Up);
	TestEqual(TEXT("The up arrow key moves the selection"), Take(Selected), FString(TEXT("volume")));

	Widget->SendEvent(TEXT("pickRow"));
	Take(Selected);
	Press(EKeys::Right);
	Navigate(EUINavigation::Right);
	TestEqual(TEXT("Elements without nav-adjust navigate with left and right"), Take(Selected), FString(TEXT("b1,b2")));
	TestEqual(TEXT("and report nothing"), Take(Adjusted), FString());

	Navigate(EUINavigation::Down);
	TestEqual(TEXT("Below the row, the text field"), Take(Selected), FString(TEXT("name")));
	Press(EKeys::End);
	TestTrue(TEXT("A text field styled nav-adjust uses the left arrow key"), Press(EKeys::Left));
	Widget->OnKeyChar(Geometry, FCharacterEvent(TEXT('X'), FModifierKeysState(), 0, false));
	const TSharedPtr<FJsonValue> Typed = Widget->GetValue(TEXT("player"));
	TestEqual(TEXT("for its cursor"), Typed ? Typed->AsString() : FString(), FString(TEXT("AnXn")));
	TestEqual(TEXT("and reports nothing"), Take(Adjusted), FString());
	TestEqual(TEXT("The gamepad still leaves it"), Navigate(EUINavigation::Up), EUINavigationRule::Stop);
	TestTrue(TEXT("to the row"), Take(Selected).StartsWith(TEXT("b")));

	// Held, the D-pad and the stick adjust as often as they move the selection along the row. The widget turns them into navigation,
	// which the test delivers as Slate does. Slate's navigation config repeats the stick from the time since its last step, which the
	// test sets as frames would. The input does not go through the Slate application, where a game's input preprocessors, such as
	// CommonUI's, would take it for the player switching to a gamepad and hide the cursor for the tests that follow.
	const auto Deliver = [&](const FReply& Reply) {
		if (Reply.GetNavigationType() != EUINavigation::Invalid)
		{
			Widget->OnNavigation(Geometry, FNavigationEvent(FModifierKeysState(), 0, Reply.GetNavigationType(), Reply.GetNavigationGenesis()));
		}
	};
	const auto HoldDPad = [&](const FKey& Key) {
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Deliver(Widget->OnKeyDown(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, Index > 0, 0, 0)));
		}
		Widget->OnKeyUp(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
	};
	const double TimeBefore = FApp::GetCurrentTime();
	const auto HoldStick = [&](float Value) {
		for (int32 Frame = 0; Frame <= 15; ++Frame)
		{
			FApp::SetCurrentTime(TimeBefore + Frame * 0.04);
			Deliver(Widget->OnAnalogValueChanged(Geometry, FAnalogInputEvent(EKeys::Gamepad_LeftX, FModifierKeysState(), 0, false, 0, 0, Value)));
		}
		Widget->OnAnalogValueChanged(Geometry, FAnalogInputEvent(EKeys::Gamepad_LeftX, FModifierKeysState(), 0, false, 0, 0, 0.f));
		FApp::SetCurrentTime(TimeBefore);
	};

	Widget->SendEvent(TEXT("pickRow"));
	Count(Selected);
	HoldStick(1.f);
	const int32 Steps = Count(Selected);
	TestTrue(TEXT("Held, the stick moves the selection again and again"), Steps > 2);
	Widget->SendEvent(TEXT("pickVolume"));
	Count(Selected);
	HoldStick(1.f);
	TestEqual(TEXT("and adjusts as often"), Count(Adjusted), Steps);
	HoldStick(-1.f);
	TArray<FString> Lefts;
	Lefts.Init(TEXT("volume:Left"), Steps);
	TestEqual(TEXT("to the left too"), Take(Adjusted), FString::Join(Lefts, TEXT(",")));
	TestEqual(TEXT("while the selection stays"), Count(Selected), 0);

	Widget->SendEvent(TEXT("pickRow"));
	Count(Selected);
	HoldDPad(EKeys::Gamepad_DPad_Right);
	TestEqual(TEXT("Held, the D-pad moves the selection again and again"), Take(Selected), FString(TEXT("b1,b2,b3")));
	Widget->SendEvent(TEXT("pickVolume"));
	Count(Selected);
	HoldDPad(EKeys::Gamepad_DPad_Left);
	TestEqual(TEXT("and adjusts as often"), Take(Adjusted), FString(TEXT("volume:Left,volume:Left,volume:Left")));
	return true;
}

/** A linked style sheet without rules, such as one that holds only a comment, loads without an error. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIEmptyStyleSheetTest, "NativeWebUI.EmptyStyleSheet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIEmptyStyleSheetTest::RunTest(const FString&)
{
	// Errors in the log fail the test.
	const FString ContentDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
	const auto Load = [&](const FString& File) {
		FString Link = FPaths::ConvertRelativePathToFull(File);
		FPaths::MakePathRelativeTo(Link, *ContentDir);
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		Widget->LoadMarkup(FString::Printf(TEXT("<rml><head><link type=\"text/rcss\" href=\"%s\"/>"), *Link)
			+ TEXT("<style>#box { display: block; width: 100px; height: 10px; }</style></head><body><div id=\"box\"/></body></rml>"));
		Widget->Tick(MakePageGeometry(), 0, 0);
		const TOptional<FBox2f> Bounds = Widget->GetElementBounds(TEXT("box"));
		return Bounds ? Bounds->GetSize().X : 0.0f;
	};

	const FString Directory = FPaths::ProjectSavedDir() / TEXT("NativeWebUI");
	const TPair<const TCHAR*, FFileHelper::EEncodingOptions> Sheets[] = {
		{ TEXT(""), FFileHelper::EEncodingOptions::AutoDetect },
		{ TEXT("/* Styles come later. */\n"), FFileHelper::EEncodingOptions::AutoDetect },
		{ TEXT("\n  /* Saved with a byte order mark,\n over two lines. */  \n"), FFileHelper::EEncodingOptions::ForceUTF8 },
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sheets); ++Index)
	{
		const FString File = Directory / FString::Printf(TEXT("Empty%d.rcss"), Index);
		FFileHelper::SaveStringToFile(Sheets[Index].Key, *File, Sheets[Index].Value);
		TestEqual(FString::Printf(TEXT("Sheet %d: the document's other styles apply"), Index), Load(File), 100.0f);
		IFileManager::Get().Delete(*File);
	}

	AddExpectedMessagePlain(TEXT("Unable to open file"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	AddExpectedErrorPlain(TEXT("Failed to load style sheet"), EAutomationExpectedErrorFlags::Contains, 1);
	Load(Directory / TEXT("Missing.rcss"));
	return true;
}

/** A project setting and a widget property saved under their names before 0.2 are still read. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISettingsTest, "NativeWebUI.Settings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUISettingsTest::RunTest(const FString&)
{
	const FString Section = UNativeWebUISettings::StaticClass()->GetPathName();
	const FString& File = UNativeWebUISettings::StaticClass()->GetConfigName();
	FString Saved;
	const bool bHadValue = GConfig->GetString(*Section, TEXT("DefaultInput"), Saved, File);
	GConfig->RemoveKey(*Section, TEXT("DefaultInput"), File);
	GConfig->SetString(*Section, TEXT("InputConfig"), TEXT("/Game/Old/DA_OldInput.DA_OldInput"), File);
	TestEqual(TEXT("Old name"), NewObject<UNativeWebUISettings>()->DefaultInput.ToSoftObjectPath().ToString(),
		FString(TEXT("/Game/Old/DA_OldInput.DA_OldInput")));

	GConfig->SetString(*Section, TEXT("DefaultInput"), TEXT("/Game/New/DA_NewInput.DA_NewInput"), File);
	TestNotEqual(TEXT("The new name wins"), NewObject<UNativeWebUISettings>()->DefaultInput.ToSoftObjectPath().ToString(),
		FString(TEXT("/Game/Old/DA_OldInput.DA_OldInput")));

	GConfig->RemoveKey(*Section, TEXT("InputConfig"), File);
	GConfig->RemoveKey(*Section, TEXT("DefaultInput"), File);
	if (bHadValue)
	{
		GConfig->SetString(*Section, TEXT("DefaultInput"), *Saved, File);
	}

	// Config/DefaultNativeWebUI.ini in the plugin.
	const FCoreRedirectObjectName Widget = FCoreRedirects::GetRedirectedName(ECoreRedirectFlags::Type_Property,
		FCoreRedirectObjectName(TEXT("/Script/NativeWebUI.NativeWebUIWidget.InputConfig")));
	TestEqual(TEXT("Widget property"), Widget.ObjectName, FName(TEXT("Input")));
	return true;
}

/** A widget's own input asset decides which keys accept, go back, navigate and send events. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIInputConfigTest, "NativeWebUI.InputConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIInputConfigTest::RunTest(const FString&)
{
	// A packaged game only contains the plugin's asset if the project uses it.
	const TCHAR* DefaultPath = TEXT("/NativeWebUI/Input/DA_NativeWebUIInput.DA_NativeWebUIInput");
	const bool bHasDefault = !FPlatformProperties::RequiresCookedData() || FPackageName::DoesPackageExist(DefaultPath);
	const UNativeWebUIInputConfig* Default = bHasDefault ? LoadObject<UNativeWebUIInputConfig>(nullptr, DefaultPath) : nullptr;
	if (bHasDefault && TestNotNull(TEXT("The plugin's input asset"), Default))
	{
		const TSharedRef<FNavigationConfig> Navigation = Default->MakeNavigationConfig();
		TestEqual(TEXT("Enter accepts"), Navigation->KeyActionRules.FindRef(EKeys::Enter), EUINavigationAction::Accept);
		TestEqual(TEXT("The gamepad's accept button accepts"), Navigation->KeyActionRules.FindRef(EKeys::Virtual_Gamepad_Accept.GetVirtualKey()),
			EUINavigationAction::Accept);
		TestEqual(TEXT("Escape goes back"), Navigation->KeyActionRules.FindRef(EKeys::Escape), EUINavigationAction::Back);
		TestEqual(TEXT("The D-pad moves the selection"), Navigation->KeyEventRules.FindRef(EKeys::Gamepad_DPad_Up), EUINavigation::Up);
		TestTrue(TEXT("The left stick moves the selection"), Navigation->bAnalogNavigation
			&& Navigation->AnalogHorizontalKey == EKeys::Gamepad_LeftX && Navigation->AnalogVerticalKey == EKeys::Gamepad_LeftY);
	}

	UInputMappingContext* Mappings = NewObject<UInputMappingContext>();
	const auto MakeAction = [&](const FKey& Key) {
		UInputAction* Action = NewObject<UInputAction>();
		Mappings->MapKey(Action, Key);
		return Action;
	};
	UNativeWebUIInputConfig* Config = NewObject<UNativeWebUIInputConfig>();
	Config->MappingContext = Mappings;
	Config->Accept = MakeAction(EKeys::E);
	Config->Back = MakeAction(EKeys::Q);
	Config->Up = MakeAction(EKeys::W);
	Config->Down = MakeAction(EKeys::S);
	Config->Left = MakeAction(EKeys::Gamepad_Right2D);
	Config->Events.Add(MakeAction(EKeys::Gamepad_RightShoulder), TEXT("nextTab"));

	const TSharedRef<FNavigationConfig> Navigation = Config->MakeNavigationConfig();
	const auto Direction = [&](const FKey& Key) { return Navigation->GetNavigationDirectionFromKey(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); };
	TestEqual(TEXT("W is up"), Direction(EKeys::W), EUINavigation::Up);
	TestEqual(TEXT("The up arrow is no longer a direction"), Direction(EKeys::Up), EUINavigation::Invalid);
	TestEqual(TEXT("Tab still selects the next element"), Direction(EKeys::Tab), EUINavigation::Next);
	TestTrue(TEXT("A 2D stick moves the selection on both axes"),
		Navigation->AnalogHorizontalKey == EKeys::Gamepad_RightX && Navigation->AnalogVerticalKey == EKeys::Gamepad_RightY);

	FString Clicked;
	TArray<FString> Events;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI)
		.OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; })
		.OnUIEvent_Lambda([&](const FString& Name) { Events.Add(Name); });
	Widget->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
		<style>button, input { display: block; }</style>
		<script>
			ui.document.addEventListener("cancel", () => ui.sendEvent("back", "[]"));
			ui.document.addEventListener("nextTab", () => ui.sendEvent("tab", "[]"));
		</script>
		</head><body>
		<button id="first" autofocus="">First</button>
		<button id="second">Second</button>
		<input id="name" type="text"/>
		</body></rml>)"));
	Widget->SetInputConfig(Config);
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);

	// The widget's own asset applies while it has focus. In a game, the player's asset applies otherwise.
	const TSharedPtr<FSlateUser> User = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUser(0) : nullptr;
	const TSharedPtr<FNavigationConfig> Before = User ? User->GetUserNavigationConfig() : nullptr;
	Widget->OnFocusReceived(Geometry, FFocusEvent(EFocusCause::SetDirectly, 0));
	if (User)
	{
		const TSharedPtr<FNavigationConfig> WhileFocused = User->GetUserNavigationConfig();
		TestTrue(TEXT("Slate navigates with the asset's keys while the widget has focus"),
			WhileFocused && WhileFocused->KeyEventRules.FindRef(EKeys::W) == EUINavigation::Up);
	}

	const auto Press = [&](const FKey& Key, TCHAR Character = 0) {
		return Widget->OnKeyDown(Geometry, FKeyEvent(Key, FModifierKeysState(), 0, false, Character, 0)).IsEventHandled();
	};
	const auto Navigate = [&](EUINavigation Navigation, ENavigationGenesis Genesis) {
		return Widget->OnNavigation(Geometry, FNavigationEvent(FModifierKeysState(), 0, Navigation, Genesis)).GetBoundaryRule();
	};

	const FReply FromS = Widget->OnKeyDown(Geometry, FKeyEvent(EKeys::S, FModifierKeysState(), 0, false, TEXT('S'), 0));
	TestEqual(TEXT("S becomes Slate's navigation"), FromS.GetNavigationType(), EUINavigation::Down);
	TestEqual(TEXT("Navigation from S moves the selection"), Navigate(EUINavigation::Down, ENavigationGenesis::Keyboard), EUINavigationRule::Stop);
	TestTrue(TEXT("E accepts"), Press(EKeys::E, TEXT('E')));
	TestEqual(TEXT("E clicks the selected button"), Clicked, FString(TEXT("second")));
	TestFalse(TEXT("Escape no longer goes back"), Press(EKeys::Escape, 27));
	TestTrue(TEXT("Q goes back"), Press(EKeys::Q, TEXT('Q')));
	TestTrue(TEXT("A mapped button sends its event"), Press(EKeys::Gamepad_RightShoulder));
	TestFalse(TEXT("An unmapped button is left to the game"), Press(EKeys::Gamepad_LeftShoulder));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Events"), FString::Join(Events, TEXT(",")), FString(TEXT("back,tab")));

	Events.Reset();
	Navigate(EUINavigation::Down, ENavigationGenesis::Controller);
	TestTrue(TEXT("Q types in a text field"), Press(EKeys::Q, TEXT('Q')));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Typing does not go back"), FString::Join(Events, TEXT(",")), FString());

	const UNativeWebUIInputSubsystem* Subsystem = UNativeWebUIInputSubsystem::Find(0);
	Widget->OnFocusLost(FFocusEvent(EFocusCause::SetDirectly, 0));
	if (Subsystem)
	{
		TestTrue(TEXT("The player's asset returns when the widget loses focus"), Subsystem->GetConfig() != Config);
	}
	else if (User)
	{
		TestTrue(TEXT("The previous config returns when the widget loses focus"), User->GetUserNavigationConfig() == Before);
	}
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

/** Markup and scripts show the current language, including after it changes. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUITranslationTest, "NativeWebUI.Translation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUITranslationTest::RunTest(const FString&)
{
	const auto Translate = [](const TCHAR* Key, const TCHAR* English, const TCHAR* French) {
		FPolyglotTextData Text(ELocalizedTextSourceCategory::Engine, TEXT("NativeWebUITest"), Key, English, TEXT("en"));
		Text.AddLocalizedString(TEXT("fr"), French);
		FTextLocalizationManager::Get().RegisterPolyglotTextData(Text);
	};
	Translate(TEXT("Ammo"), TEXT("Bullets: {{ammo}}"), TEXT("{{ammo}} balles"));
	Translate(TEXT("Play"), TEXT("Play"), TEXT("Jouer"));

	const FString Language = FInternationalization::Get().GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { FInternationalization::Get().SetCurrentLanguage(Language); };
	FInternationalization::Get().SetCurrentLanguage(TEXT("en"));

	TSharedRef<SNativeWebUI> Markup = SNew(SNativeWebUI);
	Markup->SetValue(TEXT("ammo"), MakeShared<FJsonValueNumber>(5));
	Markup->LoadMarkup(TEXT(R"(<rml><head><style>body { font-family: Roboto; }</style></head><body>
		<p id="ammo">(NSLOCTEXT("NativeWebUITest", "Ammo", "Bullets: {{ammo}}"))</p>
		</body></rml>)"));
	TSharedRef<SNativeWebUI> Script = SNew(SNativeWebUI);
	Script->LoadMarkup(TEXT(R"(<rml><head><script>
		const label = ui.createText("");
		ui.getElementById("play").insertBefore(label, null);
		let changes = 0;
		const show = () => label.setText(NSLOCTEXT("NativeWebUITest", "Play", "Play") + changes++);
		ui.document.addEventListener("languagechange", show);
		show();
		</script><style>body { font-family: Roboto; }</style></head><body><p id="play"/></body></rml>)"));

	Markup->Tick(MakePageGeometry(), 0, 0);
	Script->Tick(MakePageGeometry(), 0, 0);
	TestEqual(TEXT("English markup"), Markup->GetElementMarkup(TEXT("ammo")), FString(TEXT("(Bullets: 5)")));
	TestEqual(TEXT("English script"), Script->GetElementMarkup(TEXT("play")), FString(TEXT("Play0")));

	FInternationalization::Get().SetCurrentLanguage(TEXT("fr"));
	Markup->Tick(MakePageGeometry(), 0, 0);
	Script->Tick(MakePageGeometry(), 0, 0);
	TestEqual(TEXT("French markup"), Markup->GetElementMarkup(TEXT("ammo")), FString(TEXT("(5 balles)")));
	TestEqual(TEXT("French script keeps its state"), Script->GetElementMarkup(TEXT("play")), FString(TEXT("Jouer1")));
	return true;
}

/** Makes the same calls as Windows does while the player composes text. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIInputMethodTest, "NativeWebUI.InputMethod",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIInputMethodTest::RunTest(const FString&)
{
	if (!FNativeWebUIRuntime::Get())
	{
		return false;
	}
	FNativeWebUIOutput Output;
	const TSharedRef<FNativeWebUITextInput> Input = MakeShared<FNativeWebUITextInput>(Output);
	Rml::Context* Context = Rml::CreateContext("InputMethodTest", Rml::Vector2i(400, 200), nullptr, &*Input);
	Input->SetContext(Context);
	const TSharedRef<FNativeWebUIData> Data = MakeShared<FNativeWebUIData>();
	Data->GetBinding().Attach(*Context);
	Rml::ElementDocument* Document = Context->LoadDocumentFromMemory(R"(<rml><head><style>
		body { font-family: Roboto; font-size: 20px; } input { display: block; width: 200px; height: 30px; }
		</style></head><body><input id="name" type="text" maxlength="6" value="a"/><input id="other" type="text" value="x"/></body></rml>)");
	Document->Show();
	Context->Update();
	Rml::Element* Name = Document->GetElementById("name");
	const auto GetValue = [Name] { return FromRml(Name->GetAttribute<Rml::String>("value", "")); };

	TestTrue(TEXT("Read-only without a field"), Input->IsReadOnly());
	Name->Focus();
	TestFalse(TEXT("Writable"), Input->IsReadOnly());

	// Characters outside the basic plane take two units in Unreal's strings.
	const FString Emoji = UTF8_TO_TCHAR("\xF0\x9F\x98\x80");
	Input->SetTextInRange(0, 1, Emoji + TEXT("b"));
	TestEqual(TEXT("Replaced"), GetValue(), Emoji + TEXT("b"));
	Input->BeginComposition();
	Input->UpdateCompositionRange(2, 0);
	Input->SetTextInRange(2, 0, TEXT("ni"));
	Input->UpdateCompositionRange(2, 2);
	TestEqual(TEXT("Composing"), GetValue(), Emoji + TEXT("nib"));
	Context->Update();
	Input->SetTextInRange(2, 2, TEXT("\u4F60"));
	Input->EndComposition();
	TestEqual(TEXT("Composed"), GetValue(), Emoji + TEXT("\u4F60b"));
	uint32 Begin = 0;
	uint32 Length = 0;
	ITextInputMethodContext::ECaretPosition Caret;
	Input->GetSelectionRange(Begin, Length, Caret);
	TestEqual(TEXT("Caret"), Begin, 3u);
	TestTrue(TEXT("Caret position is known"), Output.Caret.Min.X > 20 && Output.Caret.GetSize().Y > 10);

	Input->SetTextInRange(3, 1, TEXT(""));
	TestEqual(TEXT("Deleted"), GetValue(), Emoji + TEXT("\u4F60"));
	Input->SetTextInRange(3, 0, TEXT("12345678"));
	TestEqual(TEXT("Limited"), GetValue(), Emoji + TEXT("\u4F601234"));

	// Moving to another field keeps what was being composed.
	Input->BeginComposition();
	Document->GetElementById("other")->Focus();
	TestEqual(TEXT("Other field"), Input->GetTextLength(), 1u);
	Document->Close();
	Context->Update();
	TestTrue(TEXT("Read-only after closing"), Input->IsReadOnly());
	Input->SetTextInRange(0, 0, TEXT("ignored"));
	Input->Unregister();
	Rml::RemoveContext("InputMethodTest");
	return true;
}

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

/** A tap clicks, dragging a finger scrolls without clicking, a flick keeps scrolling, and a touch on nothing goes to the game. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUITouchTest, "NativeWebUI.Touch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUITouchTest::RunTest(const FString&)
{
	FString Clicked;
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI).OnElementClicked_Lambda([&](const FString& Id) { Clicked = Id; });
	FString Items;
	for (int32 Index = 0; Index < 20; ++Index)
	{
		Items += FString::Printf(TEXT("<div id=\"b%d\" class=\"item\">Item %d</div>"), Index, Index);
	}
	Widget->LoadMarkup(FString::Printf(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 14px; pointer-events: none; }
		#list { position: absolute; left: 0; top: 0; width: 200px; height: 100px; overflow-y: auto; pointer-events: auto; }
		.item { display: block; height: 20px; }
		</style></head><body><div id="list">%s</div></body></rml>)"), *Items));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);

	constexpr uint32 Finger = 1;
	const auto TouchEvent = [](FVector2f Position) { return FPointerEvent(0, Finger, Position, Position, 1.f, true); };
	const auto Start = [&](float Y, float X = 50) { return Widget->OnTouchStarted(Geometry, TouchEvent(FVector2f(X, Y))).IsEventHandled(); };
	const auto Move = [&](float Y) { Widget->OnTouchMoved(Geometry, TouchEvent(FVector2f(50, Y))); };
	const auto End = [&](float Y, float X = 50) { return Widget->OnTouchEnded(Geometry, TouchEvent(FVector2f(X, Y))).IsEventHandled(); };
	// The item a tap near the top of the list clicks shows how far it has scrolled.
	const auto TopItem = [&] {
		Clicked.Reset();
		Start(10);
		End(10);
		Widget->Tick(Geometry, 0, 0);
		return Clicked.IsEmpty() ? -1 : FCString::Atoi(*Clicked.RightChop(1));
	};

	TestTrue(TEXT("A touch on a button is the document's"), Start(10));
	TestTrue(TEXT("and so is its end"), End(10));
	TestEqual(TEXT("A tap clicks"), Clicked, FString(TEXT("b0")));
	// Base.rcss gives the scrollbar its own 8 pixels at the right.
	Start(10, 196);
	End(10, 196);
	TestEqual(TEXT("The default scrollbar is beside the items, not over them"), Clicked, FString(TEXT("list")));
	TestFalse(TEXT("A touch on nothing goes to the game"), Start(150, 300));

	Clicked.Reset();
	Start(90);
	for (const float Y : { 80.f, 70.f, 60.f, 50.f, 40.f, 30.f })
	{
		Move(Y);
		Widget->Tick(Geometry, 0, 0);
	}
	// Resting the finger before lifting it stops the list where it is.
	FPlatformProcess::Sleep(0.3f);
	End(30);
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Dragging does not click"), Clicked, FString());
	TestEqual(TEXT("Dragging 60 pixels scrolls three items"), TopItem(), 3);

	Start(90);
	Move(80);
	FPlatformProcess::Sleep(0.02f);
	Move(40);
	End(40);
	for (int32 Frame = 0; Frame < 20; ++Frame)
	{
		FPlatformProcess::Sleep(0.02f);
		Widget->Tick(Geometry, 0, 0);
	}
	TestTrue(TEXT("A flick keeps scrolling after the finger lifts"), TopItem() > 6);

	Clicked.Reset();
	Start(50);
	Widget->OnMouseCaptureLost(FCaptureLostEvent(0, Finger));
	TestFalse(TEXT("A touch taken by another widget ends"), End(50));
	TestEqual(TEXT("and does not click"), Clicked, FString());
	TestTrue(TEXT("The next touch works"), TopItem() >= 0);
	return true;
}

/** Where the platform has an on-screen keyboard, clicking a text field or pressing accept on it shows the keyboard, whose text reaches the field. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIVirtualKeyboardTest, "NativeWebUI.VirtualKeyboard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIVirtualKeyboardTest::RunTest(const FString&)
{
	IConsoleVariable* Setting = IConsoleManager::Get().FindConsoleVariable(TEXT("NativeWebUI.VirtualKeyboard"));
	if (!TestNotNull(TEXT("The console variable exists"), Setting))
	{
		return false;
	}
	bool bShown = false;
	int32 NumShown = 0;
	TSharedPtr<IVirtualKeyboardEntry> Entry;
	FNativeWebUITextInput::ShowVirtualKeyboardForTests = [&](bool bShow, TSharedPtr<IVirtualKeyboardEntry> InEntry) {
		bShown = bShow;
		NumShown += bShow ? 1 : 0;
		if (bShow)
		{
			Entry = InEntry;
		}
	};
	ON_SCOPE_EXIT
	{
		FNativeWebUITextInput::ShowVirtualKeyboardForTests = nullptr;
		Setting->Set(0, ECVF_SetByCode);
	};

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->SetValue(TEXT("player"), MakeShared<FJsonValueString>(TEXT("Ann")));
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 20px; }
		input, textarea { display: block; width: 300px; height: 40px; tab-index: auto; nav: auto; }
		</style></head><body>
		<input id="name" type="text" inputmode="email" placeholder="Your name" data-value="player"/>
		<textarea id="notes" data-value="notes"/>
		</body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);
	const auto Click = [&](float Y) {
		Widget->OnMouseButtonDown(Geometry, MakePointerEvent(FVector2f(100, Y)));
		Widget->OnMouseButtonUp(Geometry, MakePointerEvent(FVector2f(100, Y)));
		Widget->Tick(Geometry, 0, 0);
	};

	Click(20);
	TestEqual(TEXT("Not shown where the platform has no on-screen keyboard"), NumShown, 0);

	Setting->Set(1, ECVF_SetByCode);
	Click(20);
	if (!TestTrue(TEXT("Clicking a text field shows the keyboard"), bShown && Entry.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("It reads the field's text"), Entry->GetText().ToString(), FString(TEXT("Ann")));
	TestEqual(TEXT("and its placeholder"), Entry->GetHintText().ToString(), FString(TEXT("Your name")));
	TestEqual(TEXT("inputmode chooses the keys"), static_cast<int32>(Entry->GetVirtualKeyboardType()), static_cast<int32>(Keyboard_Email));
	TestFalse(TEXT("An input is one line"), Entry->IsMultilineEntry());

	Entry->SetTextFromVirtualKeyboard(FText::FromString(TEXT("Bea")), ETextEntryType::TextEntryAccepted);
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("The keyboard's text reaches the field and the game"), Widget->GetValue(TEXT("player"))->AsString(), FString(TEXT("Bea")));
	Entry->SetTextFromVirtualKeyboard(FText::FromString(TEXT("Cy")), ETextEntryType::TextEntryCanceled);
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Cancelling keeps the text"), Widget->GetValue(TEXT("player"))->AsString(), FString(TEXT("Bea")));

	Click(60);
	TestTrue(TEXT("Another field shows the keyboard for itself"), bShown && Entry->IsMultilineEntry());
	Entry->SetTextFromVirtualKeyboard(FText::FromString(TEXT("line one\nline two")), ETextEntryType::TextEntryAccepted);
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("A text area takes several lines"), Widget->GetValue(TEXT("notes"))->AsString(), FString(TEXT("line one\nline two")));

	const int32 Before = NumShown;
	const FKeyEvent Accept(EKeys::Gamepad_FaceButton_Bottom, FModifierKeysState(), 0, false, 0, 0);
	TestTrue(TEXT("The accept button on a text field is handled"), Widget->OnKeyDown(Geometry, Accept).IsEventHandled());
	TestEqual(TEXT("and shows the keyboard"), NumShown, Before + 1);

	Widget->OnFocusLost(FFocusEvent(EFocusCause::Cleared, 0));
	TestFalse(TEXT("Losing focus hides it"), bShown);
	return true;
}

/** A script that runs too long or uses too much memory is stopped with an error, and the document's other scripts keep working. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIScriptLimitsTest, "NativeWebUI.ScriptLimits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIScriptLimitsTest::RunTest(const FString&)
{
	AddExpectedErrorPlain(TEXT("A script ran for longer than 0.2 seconds and was stopped"), EAutomationExpectedErrorFlags::Contains, 2);
	AddExpectedErrorPlain(TEXT("The document's scripts tried to use more than 16 MB"), EAutomationExpectedErrorFlags::Contains, 1);

	UNativeWebUISettings* Settings = GetMutableDefault<UNativeWebUISettings>();
	const TGuardValue<float> TimeGuard(Settings->ScriptTimeLimit, 0.2f);
	const TGuardValue<int32> MemoryGuard(Settings->ScriptMemoryLimit, 16);

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	const double Start = FPlatformTime::Seconds();
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>body, div { display: block; font-family: Roboto; }</style>
		<script>
		const show = (id, text) => { const element = ui.createElement("div"); element.setAttribute("id", id);
			element.insertBefore(ui.createText(text), null); ui.getElementById("root").insertBefore(element, null); };
		</script>
		<script>try { while (true) { } } catch { show("caught", "the time limit was caught"); }</script>
		<script>{ const hoard = []; while (true) hoard.push(new Array(100000).fill(1)); }</script>
		<script>{ const again = []; for (let i = 0; i < 3; ++i) again.push(new Array(100000).fill(1)); show("memory", "memory was freed"); }</script>
		<script>function down(n) { return down(n + 1) + 1; } try { down(0); } catch (error) { show("stack", error.name); }</script>
		<script>show("after", "still running"); setTimeout(() => { while (true) { } }, 0); setTimeout(() => show("timer", "timers run"), 0);</script>
		</head><body><div id="root"/></body></rml>)"));
	TestTrue(TEXT("An endless loop is stopped soon after the limit"), FPlatformTime::Seconds() - Start < 2.0);
	TestFalse(TEXT("A script cannot catch being stopped"), Widget->GetElementBounds(TEXT("caught")).IsSet());
	TestEqual(TEXT("A script that used too much memory is stopped, and its memory is freed"), Widget->GetElementMarkup(TEXT("memory")), FString(TEXT("memory was freed")));
	TestEqual(TEXT("Endless recursion is a RangeError"), Widget->GetElementMarkup(TEXT("stack")), FString(TEXT("RangeError")));
	TestEqual(TEXT("Later scripts run"), Widget->GetElementMarkup(TEXT("after")), FString(TEXT("still running")));

	Widget->Tick(MakePageGeometry(), 0, 0);
	TestEqual(TEXT("A timer after a stopped timer runs"), Widget->GetElementMarkup(TEXT("timer")), FString(TEXT("timers run")));
	return true;
}

/** "valuechange" names the values that changed, so that React renders only the components that show them. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIValueChangeTest, "NativeWebUI.ValueChange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIValueChangeTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><script>
		const log = [];
		const text = ui.createText("");
		ui.getElementById("log").insertBefore(text, null);
		ui.document.addEventListener("valuechange", event => {
			log.push(JSON.parse(event.names).join(","));
			text.setText(log.join(" "));
		});
		</script><style>body { font-family: Roboto; }</style></head><body><div id="log"/></body></rml>)"));
	const FGeometry Geometry = MakePageGeometry();
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Nothing changed"), Widget->GetElementMarkup(TEXT("log")), FString());

	Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(50));
	Widget->SetValue(TEXT("ammo"), MakeShared<FJsonValueNumber>(10));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Both changes in one event"), Widget->GetElementMarkup(TEXT("log")), FString(TEXT("ammo,health")));

	Widget->Tick(Geometry, 0, 0);
	Widget->SetValue(TEXT("ammo"), MakeShared<FJsonValueNumber>(9));
	Widget->Tick(Geometry, 0, 0);
	TestEqual(TEXT("Only the changed value"), Widget->GetElementMarkup(TEXT("log")), FString(TEXT("ammo,health ammo")));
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

namespace
{
	/** Draws a widget in a window of 400 x 200 pixels, keeps the result as an image file and checks its pixels. */
	struct FScreenshot
	{
		FScreenshot(FAutomationTestBase& InTest, const TSharedRef<SWidget>& Widget, const TCHAR* Name)
			: Test(InTest)
		{
			TSharedRef<SWindow> Window = SNew(SWindow)
				.ClientSize(FVector2D(400, 200)).AdjustInitialSizeAndPositionForDPIScale(false).CreateTitleBar(false)
				.FocusWhenFirstShown(false)[Widget];
			FSlateApplication::Get().AddWindow(Window);
			FSlateApplication::Get().TakeScreenshot(Widget, Pixels, Size); // The first frame uploads textures.
			// Between frames, a ticker draws the materials that the first frame showed.
			FNativeWebUIRuntime::Get()->GetMaterials().Draw();
			const bool bCaptured = FSlateApplication::Get().TakeScreenshot(Widget, Pixels, Size);
			FSlateApplication::Get().DestroyWindowImmediately(Window);
			if (!Test.TestTrue(TEXT("Screenshot taken"), bCaptured && Size.X >= 400 && Size.Y >= 200))
			{
				Size = FIntVector(400, 200, 0);
				Pixels.Init(FColor::Magenta, Size.X * Size.Y);
			}
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI") / Name), FImageView(Pixels.GetData(), Size.X, Size.Y));
		}

		FColor Get(int32 X, int32 Y) const { return Pixels[Y * Size.X + X]; }

		void Expect(const TCHAR* What, int32 X, int32 Y, FColor Color, int32 Tolerance = 3) const
		{
			const FColor Actual = Get(X, Y);
			const bool bMatches = FMath::Abs(Actual.R - Color.R) <= Tolerance && FMath::Abs(Actual.G - Color.G) <= Tolerance
				&& FMath::Abs(Actual.B - Color.B) <= Tolerance;
			Test.TestTrue(FString::Printf(TEXT("%s: expected %s, got %s"), What, *Color.ToString(), *Actual.ToString()), bMatches);
		}

		FAutomationTestBase& Test;
		TArray<FColor> Pixels;
		FIntVector Size;
	};
}

/**
 * Every benchmark scene loads and shows its values, a document that does not change is not recorded again, and no scene is very slow.
 * The limit only catches large regressions; docs/performance.md describes how to measure.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIBenchmarkTest, "NativeWebUI.Benchmark",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIBenchmarkTest::RunTest(const FString&)
{
	constexpr int32 NumFrames = 20;
	for (const FString& Scene : NativeWebUIBenchmark::GetScenes())
	{
		const TOptional<FNativeWebUIBenchmarkResult> Result = NativeWebUIBenchmark::Run(Scene, NumFrames, 5, FIntPoint(1280, 720));
		if (!TestTrue(FString::Printf(TEXT("%s runs"), *Scene), Result.IsSet()))
		{
			continue;
		}
		AddInfo(FString::Printf(TEXT("%s: %.3f ms per frame on the game thread, %.3f ms on the render thread, %.1f ms to start"), *Scene,
			Result->GameMedian, Result->RenderThreadMean, Result->StartTime));
		TestTrue(FString::Printf(TEXT("%s shows its values"), *Scene), Result->bWorks);
		TestTrue(FString::Printf(TEXT("%s takes less than 50 ms per frame (%.3f ms)"), *Scene, Result->GameMedian), Result->GameMedian < 50.0);
		if (Scene == TEXT("static") || Scene == TEXT("list"))
		{
			TestEqual(FString::Printf(TEXT("%s is not recorded again"), *Scene), Result->NumRecordings, 0);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("%s is recorded every frame"), *Scene), Result->NumRecordings, NumFrames);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIRenderTest, "NativeWebUI.Render",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIRenderTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(Page);
	const FScreenshot Screenshot(*this, Widget, TEXT("RenderTest.png"));

	Screenshot.Expect(TEXT("Opaque colour"), 50, 50, FColor(255, 0, 0));
	Screenshot.Expect(TEXT("Background"), 300, 180, FColor(0x10, 0x20, 0x30));
	// Browsers blend in sRGB: half of #00ff00 over #102030.
	Screenshot.Expect(TEXT("Translucent colour"), 250, 50, FColor(8, 144, 24));

	const TOptional<FBox2f> Text = Widget->GetElementBounds(TEXT("text"));
	int32 Brightest = 0;
	for (int32 Y = Text->Min.Y; Y < Text->Max.Y; ++Y)
	{
		for (int32 X = 0; X < 60; ++X)
		{
			Brightest = FMath::Max<int32>(Brightest, Screenshot.Get(X, Y).R);
		}
	}
	TestTrue(TEXT("Text is drawn in white"), Brightest > 240);

	const int32 ClipY = Widget->GetElementBounds(TEXT("clip"))->GetCenter().Y;
	Screenshot.Expect(TEXT("Inside overflow: hidden"), 25, ClipY, FColor(0, 0, 255));
	Screenshot.Expect(TEXT("Outside overflow: hidden"), 100, ClipY, FColor(0x10, 0x20, 0x30));

	int32 NumBlended = 0;
	for (int32 Y = 120; Y < 140; ++Y)
	{
		for (int32 X = 300; X < 320; ++X)
		{
			const uint8 Red = Screenshot.Get(X, Y).R;
			NumBlended += Red > 0x30 && Red < 0xe0;
		}
	}
	TestTrue(FString::Printf(TEXT("Rounded corner is smooth (%d blended pixels)"), NumBlended), NumBlended >= 10);
	Screenshot.Expect(TEXT("Inside a rounded box's straight edge"), 300, 150, FColor::White);
	Screenshot.Expect(TEXT("Outside a rounded box's straight edge"), 299, 150, FColor(0x10, 0x20, 0x30));
	return true;
}

/** Image files and texture assets keep their colours and transparency. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIImageTest, "NativeWebUI.Image",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIImageTest::RunTest(const FString&)
{
	FColor Pixels[16];
	for (int32 Index = 0; Index < 16; ++Index)
	{
		Pixels[Index] = Index % 4 < 2 ? FColor(200, 100, 0, 128) : FColor(0, 0, 255);
	}
	FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/Translucent.png")), FImageView(Pixels, 4, 4));

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; }
		img, #tiled { position: absolute; top: 10px; width: 60px; height: 60px; }
		#tiled { left: 150px; decorator: image(../Saved/NativeWebUI/Translucent.png repeat); }
		</style></head><body>
		<img src="../Saved/NativeWebUI/Translucent.png" style="left: 10px"/>
		<img src="/Engine/EngineResources/Gray" style="left: 80px"/>
		<div id="tiled"/>
		</body></rml>)"));
	const FScreenshot Screenshot(*this, Widget, TEXT("ImageTest.png"));

	Screenshot.Expect(TEXT("Translucent image file"), 20, 40, FColor(227, 177, 127));

	FSlateBrush Brush;
	Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Gray")));
	const TSharedRef<SWidget> Image = SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SColorBlock).Color(FLinearColor::White)]
		+ SOverlay::Slot()[SNew(SImage).Image(&Brush)];
	const FScreenshot Reference(*this, Image, TEXT("ImageReference.png"));
	Screenshot.Expect(TEXT("Texture asset, as Slate draws it"), 95, 25, Reference.Get(100, 50));
	Screenshot.Expect(TEXT("Edge of an image, which must not show the opposite edge"), 80, 25, Reference.Get(100, 50));
	Screenshot.Expect(TEXT("First pixel of a tile"), 150, 40, FColor(227, 177, 127));
	Screenshot.Expect(TEXT("Same pixel of the next tile"), 154, 40, FColor(227, 177, 127));
	Screenshot.Expect(TEXT("Last pixel of a tile"), 157, 40, FColor(0, 0, 255));
	return true;
}

/** Characters that the document's font lacks come from the engine's fallback fonts. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUILanguagesTest, "NativeWebUI.Languages",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUILanguagesTest::RunTest(const FString&)
{
	const FString Language = FInternationalization::Get().GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { FInternationalization::Get().SetCurrentLanguage(Language); };
	FInternationalization::Get().SetCurrentLanguage(TEXT("ja"));

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 20px; background-color: #ffffff; color: #000000; }
		p { display: block; } span { display: inline-block; }
		#box { width: 100px; }
		</style></head><body>
		<p><span id="chinese">你好</span> <b>你好</b> こんにちは</p>
		<p><span id="korean">안녕</span></p>
		<p><span id="thai">สวัสดี</span></p>
		<p>Привет Γειά</p>
		<p id="box">こんにちはこんにちは</p>
		</body></rml>)"));
	const FScreenshot Screenshot(*this, Widget, TEXT("Languages.png"));
	const auto GetSize = [&](const TCHAR* Id) { return Widget->GetElementBounds(Id).Get(FBox2f(ForceInit)).GetSize(); };
	TestTrue(TEXT("Chinese"), FMath::IsNearlyEqual(GetSize(TEXT("chinese")).X, 40.0f, 3.0f));
	TestTrue(TEXT("Korean"), GetSize(TEXT("korean")).X > 30);
	TestTrue(TEXT("Thai"), GetSize(TEXT("thai")).X > 20);
	TestTrue(TEXT("Long Japanese text uses two lines"), GetSize(TEXT("box")).Y > GetSize(TEXT("chinese")).Y * 1.8f);
	return true;
}

namespace
{
	/** Keeps what the plugin logs at Log verbosity or above while it exists. */
	struct FLogCapture final : FOutputDevice
	{
		FLogCapture() { GLog->AddOutputDevice(this); }
		virtual ~FLogCapture() override { GLog->RemoveOutputDevice(this); }

		virtual bool CanBeUsedOnAnyThread() const override { return true; }
		virtual bool CanBeUsedOnMultipleThreads() const override { return true; }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			if (Category == LogNativeWebUI.GetCategoryName())
			{
				FScopeLock Lock(&Mutex);
				Lines.Add(Text);
			}
		}

		int32 Num()
		{
			GLog->Flush();
			FScopeLock Lock(&Mutex);
			return Lines.Num();
		}

		/** Counts the lines from First on that contain Part. */
		int32 Count(const TCHAR* Part, int32 First = 0)
		{
			GLog->Flush();
			FScopeLock Lock(&Mutex);
			int32 Count = 0;
			for (int32 Index = First; Index < Lines.Num(); ++Index)
			{
				Count += Lines[Index].Contains(Part);
			}
			return Count;
		}

	private:
		FCriticalSection Mutex;
		TArray<FString> Lines;
	};
}

/**
 * Documents can declare the same variable font, with or without a weight. RmlUi 6.3 freed a variable font's file when the first of
 * its named instances was already loaded, then read the freed memory for the next instance ("FreeType error 2"). An error fails the
 * test. A declaration that only repeats one already loaded is not logged again.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIVariableFontTest, "NativeWebUI.VariableFont",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIVariableFontTest::RunTest(const FString&)
{
	// Without a weight, every named instance of the font loads, as for a page that declares a variable font once.
	const auto MakeDocument = [](const TCHAR* Family, const TCHAR* FontFaces) {
		return FString::Printf(TEXT(R"(<rml><head><style>%s
			body { width: 400px; height: 200px; background-color: #000000; color: #ffffff; font-size: 40px; font-family: %s; }
			div { display: block; position: absolute; top: 20px; }
			#thin { left: 20px; font-weight: 100; }
			#black { left: 220px; font-weight: 900; }
			</style></head><body><div id="thin">AAA</div><div id="black">AAA</div></body></rml>)"), FontFaces, Family);
	};
	const TCHAR* FontFace = TEXT(R"(@font-face { font-family: TestVariable; src: /NativeWebUI/Tests/NativeWebUITestVariable.ttf; })");

	FLogCapture Log;
	TSharedRef<SNativeWebUI> First = SNew(SNativeWebUI);
	First->LoadMarkup(MakeDocument(TEXT("TestVariable"), FontFace));
	const int32 AfterFirst = Log.Num();
	TSharedRef<SNativeWebUI> Second = SNew(SNativeWebUI);
	Second->LoadMarkup(MakeDocument(TEXT("TestVariable"), FontFace));
	TestEqual(TEXT("The second document's declaration is not logged"), Log.Count(TEXT("Font face"), AfterFirst), 0);

	// One weight first, then all of them: the first instance is already loaded when the others are.
	TSharedRef<SNativeWebUI> Overlapping = SNew(SNativeWebUI);
	Overlapping->LoadMarkup(MakeDocument(TEXT("TestVariableOverlap"), TEXT(R"(
		@font-face { font-family: TestVariableOverlap; src: /NativeWebUI/Tests/NativeWebUITestVariable.ttf; font-weight: 100; }
		@font-face { font-family: TestVariableOverlap; src: /NativeWebUI/Tests/NativeWebUITestVariable.ttf; })")));
	TestEqual(TEXT("A face that is already loaded is not logged"), Log.Count(TEXT("already loaded")), 0);

	// The letter A's bar is 9 times as wide at weight 900 as at 100.
	for (const TSharedRef<SNativeWebUI>& Widget : { Second, Overlapping })
	{
		const FScreenshot Screenshot(*this, Widget, Widget == Second ? TEXT("VariableFont.png") : TEXT("VariableFontOverlap.png"));
		const auto GetInk = [&](const TCHAR* Id) {
			const FBox2f Box = Widget->GetElementBounds(Id).Get(FBox2f(ForceInit));
			int64 Ink = 0;
			for (int32 Y = FMath::Max(0, FMath::FloorToInt32(Box.Min.Y)); Y < FMath::Min(200, FMath::CeilToInt32(Box.Max.Y)); ++Y)
			{
				for (int32 X = FMath::Max(0, FMath::FloorToInt32(Box.Min.X)); X < FMath::Min(400, FMath::CeilToInt32(Box.Max.X)); ++X)
				{
					Ink += Screenshot.Get(X, Y).R;
				}
			}
			return Ink;
		};
		const int64 Thin = GetInk(TEXT("thin"));
		const int64 Black = GetInk(TEXT("black"));
		TestTrue(FString::Printf(TEXT("Weight 900 is darker than weight 100 (%lld and %lld)"), Black, Thin), Thin > 0 && Black > Thin * 4);
	}
	return true;
}

/** Documents are only drawn again after a change, so each kind of change must be noticed. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIRedrawTest, "NativeWebUI.Redraw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIRedrawTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; }
		div { position: absolute; top: 10px; width: 60px; height: 60px; }
		#flat { left: 10px; background-color: #ff0000; }
		#gradient { left: 80px; decorator: linear-gradient(#ff0000, #ff0000); }
		#clip { left: 150px; overflow: hidden; }
		#inner { position: static; display: block; background-color: #ff0000; }
		</style></head><body><div id="flat"/><div id="gradient"/><div id="clip"><div id="inner"/></div></body></rml>)"));
	const FScreenshot Before(*this, Widget, TEXT("RedrawBefore.png"));
	Before.Expect(TEXT("Colour"), 40, 40, FColor(255, 0, 0));
	Before.Expect(TEXT("Gradient"), 110, 40, FColor(255, 0, 0));
	Before.Expect(TEXT("Clipped"), 180, 60, FColor(255, 0, 0));

	Widget->SetElementStyle(TEXT("flat"), TEXT("background-color"), TEXT("#0000ff"));
	const FScreenshot Color(*this, Widget, TEXT("RedrawColor.png"));
	Color.Expect(TEXT("Changed colour"), 40, 40, FColor(0, 0, 255));
	Widget->SetElementStyle(TEXT("gradient"), TEXT("decorator"), TEXT("linear-gradient(#0000ff, #0000ff)"));
	const FScreenshot Gradient(*this, Widget, TEXT("RedrawGradient.png"));
	Gradient.Expect(TEXT("Changed gradient"), 110, 40, FColor(0, 0, 255));
	Widget->SetElementStyle(TEXT("clip"), TEXT("height"), TEXT("30px"));
	const FScreenshot Clip(*this, Widget, TEXT("RedrawClip.png"));
	Clip.Expect(TEXT("Changed clipping"), 180, 60, FColor::White);
	return true;
}

/** A document that does not change is not recorded again, but stays on screen; changes and animations are recorded. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISkipRecordingTest, "NativeWebUI.SkipRecording",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUISkipRecordingTest::RunTest(const FString&)
{
	if (!TestNotNull(TEXT("RmlUi is running"), FNativeWebUIRuntime::Get()))
	{
		return false;
	}
	const FNativeWebUIRenderer& Renderer = FNativeWebUIRuntime::Get()->GetRenderer();
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; font-family: Roboto; font-size: 20px; }
		#box { position: absolute; left: 10px; top: 10px; width: 60px; height: 60px; background-color: #ff0000; }
		#box.wide { width: 300px; transition: width 10s linear-in-out; }
		#count { position: absolute; left: 10px; top: 100px; }
		</style></head><body><div id="box"/><div id="count">{{count}}</div></body></rml>)"));

	TSharedRef<SWindow> Window = SNew(SWindow)
		.ClientSize(FVector2D(400, 200)).AdjustInitialSizeAndPositionForDPIScale(false).CreateTitleBar(false).FocusWhenFirstShown(false)[Widget];
	FSlateApplication::Get().AddWindow(Window);
	TArray<FColor> Pixels;
	FIntVector Size;
	const auto Draw = [&](int32 Frames) {
		const uint64 Before = Renderer.GetNumRecordings();
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			FSlateApplication::Get().TakeScreenshot(Widget, Pixels, Size);
		}
		return Renderer.GetNumRecordings() - Before;
	};
	const auto IsBlueAt = [&](int32 X, int32 Y) {
		return Size.X >= 400 && Size.Y >= 200 && Pixels[Y * Size.X + X].B > 200 && Pixels[Y * Size.X + X].R < 50;
	};

	Draw(3);
	TestEqual(TEXT("An unchanged document is not recorded"), Draw(3), 0ull);

	Widget->SetElementStyle(TEXT("box"), TEXT("background-color"), TEXT("#0000ff"));
	TestTrue(TEXT("A changed style is recorded"), Draw(1) > 0);
	Draw(1); // A change is also recorded on the next frame.
	TestEqual(TEXT("and then no more"), Draw(3), 0ull);
	TestTrue(TEXT("The last picture stays on screen"), IsBlueAt(40, 40));

	Widget->SetValue(TEXT("count"), MakeShared<FJsonValueNumber>(5));
	TestTrue(TEXT("A changed value is recorded"), Draw(1) > 0);
	Draw(2);
	TestEqual(TEXT("A document is not recorded after a value change"), Draw(3), 0ull);

	Widget->SetElementClass(TEXT("box"), TEXT("wide"), true);
	Draw(1);
	TestEqual(TEXT("A transition is recorded on every frame"), Draw(3), 3ull);

	FSlateApplication::Get().DestroyWindowImmediately(Window);
	return true;
}

/** Gradients, rounded clipping, box shadows and blur. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIEffectsTest, "NativeWebUI.Effects",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIEffectsTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; }
		div { display: block; }
		body > div { position: absolute; width: 60px; height: 60px; }
		#linear { left: 10px; top: 10px; decorator: linear-gradient(to right, #ff0000, #0000ff); }
		#radial { left: 80px; top: 10px; decorator: radial-gradient(circle closest-side, #ffffff, #000000); }
		#conic { left: 150px; top: 10px; decorator: conic-gradient(#ff0000 25%, #00ff00 25% 50%, #0000ff 50%); border-radius: 30px; }
		#clip { left: 10px; top: 100px; border-radius: 20px; overflow: hidden; }
		#inner { width: 60px; height: 60px; background-color: #0000ff; }
		#shadow { left: 100px; top: 100px; background-color: #ff0000; box-shadow: #000000 0px 0px 20px; }
		#inset { left: 190px; top: 100px; background-color: #ffffff; box-shadow: #000000 0px 0px 20px inset; }
		#blur { left: 280px; top: 100px; background-color: #000000; filter: blur(5px); }
		#bar { left: 0px; top: 190px; width: 400px; height: 10px; background-color: #00ff00; box-shadow: #000000 0px 0px 10px; }
		</style></head><body>
		<div id="linear"/><div id="radial"/><div id="conic"/><div id="clip"><div id="inner"/></div>
		<div id="shadow"/><div id="inset"/><div id="blur"/><div id="bar"/>
		</body></rml>)"));
	const FScreenshot Screenshot(*this, Widget, TEXT("EffectsTest.png"));

	Screenshot.Expect(TEXT("Start of a linear gradient"), 10, 40, FColor(253, 0, 2));
	Screenshot.Expect(TEXT("Middle of a linear gradient"), 40, 40, FColor(126, 0, 129));
	Screenshot.Expect(TEXT("Centre of a radial gradient"), 110, 40, FColor(249, 249, 249), 5);
	Screenshot.Expect(TEXT("Halfway out in a radial gradient"), 125, 40, FColor(125, 125, 125), 5);
	Screenshot.Expect(TEXT("First quarter of a conic gradient"), 190, 30, FColor(255, 0, 0));
	Screenshot.Expect(TEXT("Second quarter of a conic gradient"), 190, 50, FColor(0, 255, 0));
	Screenshot.Expect(TEXT("Last half of a conic gradient"), 170, 40, FColor(0, 0, 255));
	Screenshot.Expect(TEXT("Inside rounded clipping"), 40, 130, FColor(0, 0, 255));
	Screenshot.Expect(TEXT("Outside rounded clipping"), 12, 102, FColor::White);
	// A blurred edge is half as dark as the shape, as in browsers.
	Screenshot.Expect(TEXT("Box with a shadow"), 101, 130, FColor(255, 0, 0));
	Screenshot.Expect(TEXT("Shadow next to its box"), 99, 130, FColor(133, 133, 133), 8);
	Screenshot.Expect(TEXT("End of the shadow"), 72, 130, FColor::White);
	Screenshot.Expect(TEXT("Inset shadow at the edge"), 190, 130, FColor(133, 133, 133), 8);
	Screenshot.Expect(TEXT("Inset shadow one pixel further"), 191, 130, FColor(143, 143, 143), 5);
	Screenshot.Expect(TEXT("Inside an inset shadow"), 220, 130, FColor::White);
	Screenshot.Expect(TEXT("Edge of a blurred element"), 280, 130, FColor(117, 117, 117), 8);
	// The shadow must not resize its element, though both together are larger than the screen.
	Screenshot.Expect(TEXT("Bar as wide as the screen"), 0, 190, FColor(0, 255, 0));
	Screenshot.Expect(TEXT("Shadow of the bar"), 200, 189, FColor(138, 138, 138), 10);
	return true;
}

/** Filters, masks, and redrawing when one changes. The colours are what browsers draw. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIFiltersTest, "NativeWebUI.Filters",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIFiltersTest::RunTest(const FString&)
{
	struct FExample
	{
		const TCHAR* Style;
		FColor Expected;
	};
	const FExample Examples[] = {
		{ TEXT("filter: brightness(0.5)"), FColor(100, 50, 25) },
		{ TEXT("filter: brightness(200%)"), FColor(255, 200, 100) },
		{ TEXT("filter: contrast(0.5)"), FColor(164, 114, 89) },
		{ TEXT("filter: grayscale(1)"), FColor(118, 118, 118) },
		{ TEXT("filter: invert(1)"), FColor(55, 155, 205) },
		{ TEXT("filter: opacity(0.5)"), FColor(228, 178, 153) },
		{ TEXT("filter: saturate(2)"), FColor(255, 82, 0) },
		{ TEXT("filter: sepia(1)"), FColor(165, 147, 114) },
		{ TEXT("filter: hue-rotate(90deg)"), FColor(50, 146, 35) },
		{ TEXT("filter: brightness(0.5) invert(1)"), FColor(155, 205, 230) },
		{ TEXT("filter: invert(1) brightness(0.5)"), FColor(27, 77, 102) },
		{ TEXT("background-color: #c8643280; filter: invert(1)"), FColor(155, 205, 230) },
		{ TEXT("background-color: #c8643280; filter: brightness(10)"), FColor(255, 255, 255) },
		{ TEXT("background-color: transparent; backdrop-filter: invert(1)"), FColor(0, 0, 0) },
		{ TEXT("mask-image: linear-gradient(#00000080, #00000080)"), FColor(228, 178, 153) },
		{ TEXT("filter: invert(1); mask-image: linear-gradient(#00000080, #00000080)"), FColor(155, 205, 230) },
	};
	FString Boxes;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Examples); ++Index)
	{
		Boxes += FString::Printf(TEXT("<div style=\"left: %dpx; top: %dpx; %s\"/>"), Index % 8 * 50, Index / 8 * 50, Examples[Index].Style);
	}
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; }
		div { display: block; position: absolute; width: 40px; height: 40px; background-color: #c86432; }
		#shadow { left: 20px; top: 130px; filter: drop-shadow(#0000ff 10px -10px 0px); }
		#soft { left: 100px; top: 130px; filter: drop-shadow(#000000 0px 0px 5px); }
		#mask { left: 180px; top: 130px; mask-image: linear-gradient(to right, #000000 50%, #00000000 50%); }
		#change { left: 260px; top: 130px; filter: invert(1); }
		</style></head><body><div id="shadow"/><div id="soft"/><div id="mask"/><div id="change"/>)") + Boxes + TEXT("</body></rml>"));
	const FScreenshot Screenshot(*this, Widget, TEXT("FiltersTest.png"));

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Examples); ++Index)
	{
		Screenshot.Expect(Examples[Index].Style, Index % 8 * 50 + 20, Index / 8 * 50 + 20, Examples[Index].Expected);
	}
	const FColor Plain(200, 100, 50);
	Screenshot.Expect(TEXT("Element over its shadow"), 58, 131, Plain);
	Screenshot.Expect(TEXT("Shadow"), 65, 125, FColor(0, 0, 255));
	Screenshot.Expect(TEXT("Outside the shadow"), 65, 162, FColor::White);
	Screenshot.Expect(TEXT("Element with a soft shadow"), 101, 150, Plain);
	Screenshot.Expect(TEXT("Soft shadow"), 99, 150, FColor(138, 138, 138), 8);
	Screenshot.Expect(TEXT("Shown by a mask"), 190, 150, Plain);
	Screenshot.Expect(TEXT("Hidden by a mask"), 210, 150, FColor::White);
	Screenshot.Expect(TEXT("Filter before a change"), 280, 150, FColor(55, 155, 205));

	Widget->SetElementStyle(TEXT("change"), TEXT("filter"), TEXT("brightness(0.5)"));
	const FScreenshot Filter(*this, Widget, TEXT("FiltersChanged.png"));
	Filter.Expect(TEXT("Changed filter"), 280, 150, FColor(100, 50, 25));
	Widget->SetElementStyle(TEXT("mask"), TEXT("mask-image"), TEXT("linear-gradient(to right, #00000000 50%, #000000 50%)"));
	const FScreenshot Mask(*this, Widget, TEXT("MaskChanged.png"));
	Mask.Expect(TEXT("Hidden by a changed mask"), 190, 150, FColor::White);
	Mask.Expect(TEXT("Shown by a changed mask"), 210, 150, Plain);
	return true;
}

namespace
{
	FString GetMultisamplingName(ENativeWebUIMultisampling Samples)
	{
		return Samples == ENativeWebUIMultisampling::Off ? FString(TEXT("Off")) : FString::Printf(TEXT("%dx"), static_cast<int32>(Samples));
	}
}

/**
 * Edges turned by a transform are smoothed by multisampling. A bar 1.7 pixels thick at 45 degrees has blended edge pixels, and copies
 * of it moved by fractions of a pixel are about as heavy as each other. Without multisampling, each is two or three whole pixels wide
 * across.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISlantedEdgesTest, "NativeWebUI.SlantedEdges",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUISlantedEdgesTest::RunTest(const FString&)
{
	UNativeWebUISettings* Settings = GetMutableDefault<UNativeWebUISettings>();
	const ENativeWebUIMultisampling Default = Settings->SlantedEdgeAntiAliasing;
	const TGuardValue<ENativeWebUIMultisampling> Guard(Settings->SlantedEdgeAntiAliasing, Default);
	TestTrue(TEXT("Slanted edges are smoothed by default"), Default == ENativeWebUIMultisampling::MSAA4x);

	// Eight bars, each moved a further eighth of a pixel, and a box in perspective.
	constexpr int32 NumBars = 8;
	FString Bars;
	for (int32 Index = 0; Index < NumBars; ++Index)
	{
		Bars += FString::Printf(TEXT("<div style=\"left: %dpx; top: %dpx; transform: translateX(%.3fpx) rotate(45deg) scaleY(0.17);\"/>"),
			20 + Index % 4 * 96, 40 + Index / 4 * 100, 0.03f + Index / 8.0f);
	}
	const FString Markup = TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #000000; }
		div { display: block; position: absolute; width: 60px; height: 10px; background-color: #ffffff; }
		#perspective { left: 360px; top: 80px; width: 30px; height: 40px; transform: perspective(100px) rotateY(40deg); }
		</style></head><body><div id="perspective"/>)") + Bars + TEXT("</body></rml>");

	for (const ENativeWebUIMultisampling Samples : { ENativeWebUIMultisampling::Off, ENativeWebUIMultisampling::MSAA4x,
		ENativeWebUIMultisampling::MSAA8x })
	{
		Settings->SlantedEdgeAntiAliasing = Samples;
		const int32 Supported = FNativeWebUICanvas::GetSupportedSamples(static_cast<int32>(Samples));
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		Widget->LoadMarkup(Markup);
		const FScreenshot Screenshot(*this, Widget, *FString::Printf(TEXT("SlantedEdges%s.png"), *GetMultisamplingName(Samples)));

		// How many pixels across each bar is, from the rows through its middle, and how many of its pixels are blended.
		TArray<double> Widths;
		int32 FewestBlended = MAX_int32;
		for (int32 Index = 0; Index < NumBars; ++Index)
		{
			const FIntPoint Centre(50 + Index % 4 * 96, 45 + Index / 4 * 100);
			double Coverage = 0.0;
			int32 NumBlended = 0;
			for (int32 Y = Centre.Y - 10; Y <= Centre.Y + 10; ++Y)
			{
				for (int32 X = Centre.X - 24; X <= Centre.X + 24; ++X)
				{
					const uint8 Red = Screenshot.Get(X, Y).R;
					Coverage += Red / 255.0;
					NumBlended += Red > 20 && Red < 235;
				}
			}
			Widths.Add(Coverage / 21.0);
			FewestBlended = FMath::Min(FewestBlended, NumBlended);
		}
		const double Narrowest = FMath::Min(Widths);
		const double Widest = FMath::Max(Widths);
		double Mean = 0.0;
		for (const double Width : Widths)
		{
			Mean += Width / NumBars;
		}
		int32 PerspectiveBlended = 0;
		for (int32 Y = 70; Y < 130; ++Y)
		{
			for (int32 X = 350; X < 400; ++X)
			{
				const uint8 Red = Screenshot.Get(X, Y).R;
				PerspectiveBlended += Red > 20 && Red < 235;
			}
		}
		FString List;
		for (const double Width : Widths)
		{
			List += FString::Printf(TEXT(" %.2f"), Width);
		}
		const FString Result = FString::Printf(TEXT("%s (%d samples): bars%s pixels across, %.2f apart; at least %d blended pixels a bar, %d in perspective"),
			*GetMultisamplingName(Samples), Supported, *List, Widest - Narrowest, FewestBlended, PerspectiveBlended);
		AddInfo(Result);
		UE_LOG(LogNativeWebUI, Display, TEXT("%s"), *Result);

		if (Supported >= 4)
		{
			const FString Name = GetMultisamplingName(Samples);
			TestTrue(FString::Printf(TEXT("%s: bars have blended edge pixels (%d)"), *Name, FewestBlended), FewestBlended >= 10);
			TestTrue(FString::Printf(TEXT("%s: bars are as wide as each other within a pixel (%.2f)"), *Name, Widest - Narrowest),
				Widest - Narrowest < (Supported >= 8 ? 0.5 : 1.0));
			// 1.7 pixels at 45 degrees is 2.4 pixels across.
			TestTrue(FString::Printf(TEXT("%s: bars are as heavy as they should be (%.2f)"), *Name, Mean), FMath::Abs(Mean - 2.4) < 0.3);
			TestTrue(FString::Printf(TEXT("%s: a box in perspective has blended edge pixels (%d)"), *Name, PerspectiveBlended),
				PerspectiveBlended >= 20);
		}
	}
	return true;
}

/**
 * A document with a slanted element is drawn with multisampling, which leaves the rest of it as it was: text and straight edges do not
 * blur or move. Transforms that keep edges straight, such as scaling and turning by right angles, do not turn multisampling on.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISlantedEdgesElsewhereTest, "NativeWebUI.SlantedEdgesElsewhere",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUISlantedEdgesElsewhereTest::RunTest(const FString&)
{
	UNativeWebUISettings* Settings = GetMutableDefault<UNativeWebUISettings>();
	const TGuardValue<ENativeWebUIMultisampling> Guard(Settings->SlantedEdgeAntiAliasing, ENativeWebUIMultisampling::MSAA4x);
	if (FNativeWebUICanvas::GetSupportedSamples(4) < 4)
	{
		AddWarning(TEXT("This RHI cannot draw with multisampling."));
		return true;
	}

	const auto Draw = [this, Settings](const FString& Markup, ENativeWebUIMultisampling Samples, const TCHAR* Name, TOptional<FBox2f>* Slanted = nullptr) {
		Settings->SlantedEdgeAntiAliasing = Samples;
		TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
		Widget->LoadMarkup(Markup);
		if (Slanted)
		{
			*Slanted = Widget->GetElementBounds(TEXT("slanted"));
		}
		return FScreenshot(*this, Widget, *FString::Printf(TEXT("%s%s.png"), Name, *GetMultisamplingName(Samples)));
	};
	// Pixels may only change by Tolerance, and only where the picture without multisampling was already blended or at an edge. Elsewhere
	// a change would mean that an edge moved or blurred.
	const auto Compare = [this](const FScreenshot& Off, const FScreenshot& On, const FIntRect& Region, FIntRect Skipped, const TCHAR* What,
		int32 Tolerance) {
		int32 Largest = 0;
		int32 NumChanged = 0;
		int32 NumAwayFromEdges = 0;
		for (int32 Y = Region.Min.Y; Y < Region.Max.Y; ++Y)
		{
			for (int32 X = Region.Min.X; X < Region.Max.X; ++X)
			{
				if (Skipped.Contains(FIntPoint(X, Y)))
				{
					continue;
				}
				const FColor A = Off.Get(X, Y);
				const FColor B = On.Get(X, Y);
				const int32 Difference = FMath::Max3(FMath::Abs(A.R - B.R), FMath::Abs(A.G - B.G), FMath::Abs(A.B - B.B));
				Largest = FMath::Max(Largest, Difference);
				NumChanged += Difference > 0;
				if (Difference > 0)
				{
					bool bAtEdge = false;
					for (const FIntPoint Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
					{
						bAtEdge |= Off.Get(FMath::Clamp(X + Step.X, 0, 399), FMath::Clamp(Y + Step.Y, 0, 199)) != A;
					}
					NumAwayFromEdges += !bAtEdge;
				}
			}
		}
		const FString Result = FString::Printf(TEXT("%s: %d pixels changed, by at most %d, %d away from edges"), What, NumChanged, Largest,
			NumAwayFromEdges);
		AddInfo(Result);
		UE_LOG(LogNativeWebUI, Display, TEXT("%s"), *Result);
		TestTrue(FString::Printf(TEXT("%s look as they did"), *Result), Largest <= Tolerance && NumAwayFromEdges == 0);
	};

	const FString Mixed = TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #102030; color: #ffffff; font-family: Roboto; font-size: 18px; }
		div { display: block; position: absolute; }
		#text { left: 10px; top: 10px; width: 240px; }
		#box { left: 10px; top: 100px; width: 60px; height: 40px; background-color: #ff0000; border: 3px #ffff00; }
		#round { left: 100px; top: 100px; width: 60px; height: 60px; background-color: #ffffff; border-radius: 15px; }
		#slanted { left: 300px; top: 120px; width: 50px; height: 50px; background-color: #00ff00; transform: rotate(30deg); }
		</style></head><body>
		<div id="text">Text and edges stay sharp: Wg 0123</div><div id="box"/><div id="round"/><div id="slanted"/>
		</body></rml>)");
	TOptional<FBox2f> SlantedBounds;
	const FScreenshot Off = Draw(Mixed, ENativeWebUIMultisampling::Off, TEXT("SlantedElsewhere"), &SlantedBounds);
	const FScreenshot On = Draw(Mixed, ENativeWebUIMultisampling::MSAA4x, TEXT("SlantedElsewhere"));
	if (!TestTrue(TEXT("The slanted element is laid out"), SlantedBounds.IsSet()))
	{
		return false;
	}
	// A turned box reaches past its layout box.
	const FIntRect Slanted(FMath::FloorToInt32(SlantedBounds->Min.X) - 15, FMath::FloorToInt32(SlantedBounds->Min.Y) - 15,
		FMath::CeilToInt32(SlantedBounds->Max.X) + 15, FMath::CeilToInt32(SlantedBounds->Max.Y) + 15);
	const FIntRect None(0, 0, 0, 0);
	Compare(Off, On, FIntRect(0, 0, 260, 90), None, TEXT("Text"), 0);
	Compare(Off, On, FIntRect(0, 90, 90, 200), None, TEXT("A box with a border"), 0);
	// Multisampling counts how much of a pixel each triangle covers, which changes the smoothing at curves slightly.
	Compare(Off, On, FIntRect(90, 90, 170, 200), None, TEXT("A rounded box"), 32);
	Compare(Off, On, FIntRect(0, 0, 400, 200), Slanted, TEXT("All but the slanted element"), 32);

	// Turned by a right angle, scaled or moved, edges stay straight and the document is drawn as before.
	const FString Straight = TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #102030; }
		div { display: block; position: absolute; top: 50px; width: 50px; height: 30px; background-color: #ffffff; border-radius: 8px; }
		</style></head><body>
		<div style="left: 10px; transform: rotate(90deg);"/><div style="left: 90px; transform: rotate(180deg) scale(1.5);"/>
		<div style="left: 190px; transform: translate(0.5px, 0.25px);"/><div style="left: 270px; transform: scaleX(-1) rotate(-270deg);"/>
		</body></rml>)");
	const FScreenshot StraightOff = Draw(Straight, ENativeWebUIMultisampling::Off, TEXT("StraightTransforms"));
	const FScreenshot StraightOn = Draw(Straight, ENativeWebUIMultisampling::MSAA4x, TEXT("StraightTransforms"));
	Compare(StraightOff, StraightOn, FIntRect(0, 0, 400, 200), None, TEXT("Elements turned by right angles, scaled or moved"), 0);
	return true;
}

/** Clipping, filters, masks and opacity work on slanted elements, which are drawn with multisampling. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISlantedEffectsTest, "NativeWebUI.SlantedEffects",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUISlantedEffectsTest::RunTest(const FString&)
{
	UNativeWebUISettings* Settings = GetMutableDefault<UNativeWebUISettings>();
	const TGuardValue<ENativeWebUIMultisampling> Guard(Settings->SlantedEdgeAntiAliasing, ENativeWebUIMultisampling::MSAA4x);
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #ffffff; }
		div { display: block; }
		body > div { position: absolute; top: 40px; width: 60px; height: 60px; background-color: #c86432; transform: rotate(20deg); }
		#clip { left: 10px; overflow: hidden; border-radius: 20px; background-color: transparent; }
		#inner { width: 120px; height: 120px; background-color: #0000ff; }
		#filter { left: 90px; filter: invert(1); }
		#mask { left: 170px; mask-image: linear-gradient(to right, #000000 50%, #00000000 50%); }
		#opacity { left: 250px; opacity: 0.5; }
		#shadow { left: 330px; filter: drop-shadow(#0000ff 0px 30px 0px); }
		</style></head><body><div id="clip"><div id="inner"/></div><div id="filter"/><div id="mask"/><div id="opacity"/><div id="shadow"/>
		</body></rml>)"));
	const FScreenshot Screenshot(*this, Widget, TEXT("SlantedEffects.png"));
	Screenshot.Expect(TEXT("Inside rounded clipping"), 40, 70, FColor(0, 0, 255));
	Screenshot.Expect(TEXT("Clipped away"), 72, 45, FColor::White);
	Screenshot.Expect(TEXT("Filter"), 120, 70, FColor(55, 155, 205));
	Screenshot.Expect(TEXT("Shown by a mask"), 190, 70, FColor(200, 100, 50));
	Screenshot.Expect(TEXT("Hidden by a mask"), 215, 75, FColor::White);
	Screenshot.Expect(TEXT("Opacity"), 280, 70, FColor(228, 178, 153));
	Screenshot.Expect(TEXT("Element over its shadow"), 360, 70, FColor(200, 100, 50));
	Screenshot.Expect(TEXT("Shadow"), 350, 120, FColor(0, 0, 255));

	// The edge of a slanted element is smooth, through a filter too.
	int32 NumBlended = 0;
	for (int32 Y = 30; Y < 120; ++Y)
	{
		for (int32 X = 80; X < 160; ++X)
		{
			const FColor Pixel = Screenshot.Get(X, Y);
			NumBlended += Pixel.R > 70 && Pixel.R < 240 && Pixel.G > 165;
		}
	}
	TestTrue(FString::Printf(TEXT("A filtered slanted element has smooth edges (%d blended pixels)"), NumBlended),
		FNativeWebUICanvas::GetSupportedSamples(4) < 4 || NumBlended >= 40);
	return true;
}

#if WITH_NATIVEWEBUI_INSPECTOR
/** The inspector finds elements under the mouse, even in a HUD that ignores it, shows where styles come from, changes them and values, and keeps the log. */
/** A backdrop blur also blurs what Slate drew behind the widget, such as the game, inside the element's rounded border box. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIBackdropBlurTest, "NativeWebUI.BackdropBlur",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIBackdropBlurTest::RunTest(const FString&)
{
	// Black and white stripes 10 pixels wide, starting with black.
	TSharedRef<SHorizontalBox> Stripes = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < 40; ++Index)
	{
		Stripes->AddSlot().AutoWidth()
		[
			SNew(SBox).WidthOverride(10)[SNew(SColorBlock).Color(Index % 2 ? FLinearColor::White : FLinearColor::Black)]
		];
	}
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; }
		div { position: absolute; backdrop-filter: blur(6px); }
		#glass { left: 100px; top: 50px; width: 200px; height: 100px; border-radius: 30px; }
		#hidden { left: 0px; top: 150px; width: 60px; height: 50px; visibility: hidden; }
		#transparent { left: 330px; top: 150px; width: 60px; height: 50px; opacity: 0; }
		</style></head><body><div id="glass"/><div id="hidden"/><div id="transparent"/></body></rml>)"));
	const FScreenshot Screenshot(*this, SNew(SOverlay) + SOverlay::Slot()[Stripes] + SOverlay::Slot()[Widget], TEXT("BackdropBlur.png"));

	Screenshot.Expect(TEXT("Sharp outside the element"), 25, 100, FColor::Black);
	Screenshot.Expect(TEXT("Sharp outside the element"), 35, 100, FColor::White);
	Screenshot.Expect(TEXT("Sharp outside the rounded corner"), 102, 52, FColor::Black);
	// 30 pixels down the left edge, the corner has ended and the blur starts at the edge; a larger radius would still be sharp there.
	TestTrue(TEXT("The corner has its radius"), FMath::Abs(Screenshot.Get(102, 82).R - 0) > 20);
	Screenshot.Expect(TEXT("Sharp under a hidden element"), 15, 175, FColor::White);
	Screenshot.Expect(TEXT("Sharp under a transparent element"), 355, 175, FColor::White);
	int32 Darkest = 255;
	int32 Brightest = 0;
	for (int32 X = 160; X < 240; ++X)
	{
		Darkest = FMath::Min<int32>(Darkest, Screenshot.Get(X, 100).R);
		Brightest = FMath::Max<int32>(Brightest, Screenshot.Get(X, 100).R);
	}
	TestTrue(FString::Printf(TEXT("Blurred inside the element (from %d to %d)"), Darkest, Brightest), Darkest > 40 && Brightest < 215);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIMaterialTest, "NativeWebUI.Material",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIMaterialTest::RunTest(const FString&)
{
	// The material's colour and opacity are parameters, orange and 1 by default.
	const TCHAR* MaterialPath = TEXT("/NativeWebUI/Tests/M_NativeWebUITest.M_NativeWebUITest");
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
	if (!TestNotNull(TEXT("The test material loads"), Material))
	{
		return false;
	}
	// The screenshot draws two frames; the material's shaders must be ready by then.
	Material->GetMaterial()->EnsureIsComplete();
	FlushRenderingCommands();
	// Slate draws the same material at the left, to compare colours.
	FSlateBrush Brush;
	Brush.SetResourceObject(Material);
	AddExpectedMessage(TEXT("Could not load the material"), EAutomationExpectedMessageFlags::Contains, 0);
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #0000ff; }
		div { position: absolute; top: 20px; width: 60px; height: 60px; decorator: material(/NativeWebUI/Tests/M_NativeWebUITest); }
		#plain { left: 100px; }
		#round { left: 180px; border-radius: 30px; decorator: material(/NativeWebUI/Tests/M_NativeWebUITest animated); }
		#attribute { left: 260px; }
		#function { left: 100px; top: 110px; }
		#faded { left: 180px; top: 110px; }
		#missing { left: 260px; top: 110px; decorator: material(/NativeWebUI/Tests/NoSuchMaterial); }
		</style></head><body><div id="plain"/><div id="round"/><div id="attribute" material-color="#00ff00"/><div id="function"/>
		<div id="faded" material-opacity="0.5"/><div id="missing"/></body></rml>)"));
	TestTrue(TEXT("Sets a colour parameter"), Widget->SetElementMaterialColor(TEXT("function"), TEXT("Color"), FLinearColor(0.0f, 0.0f, 0.0f)));
	const FScreenshot Screenshot(*this, SNew(SOverlay)
		+ SOverlay::Slot()[Widget]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20, 20, 0, 0)[SNew(SBox).WidthOverride(60).HeightOverride(60)[SNew(SImage).Image(&Brush)]],
		TEXT("Material.png"));

	const FColor Slate = Screenshot.Get(50, 50);
	TestTrue(FString::Printf(TEXT("Slate draws the material orange (%s)"), *Slate.ToString()), Slate.R > 200 && Slate.G > 60 && Slate.G < 200 && Slate.B < 30);
	Screenshot.Expect(TEXT("The document draws it as Slate does"), 130, 50, Slate);
	Screenshot.Expect(TEXT("Filled to the edge"), 101, 21, Slate);
	Screenshot.Expect(TEXT("Clipped by border-radius"), 183, 23, FColor::Blue);
	Screenshot.Expect(TEXT("Inside the rounded element"), 210, 50, Slate);
	Screenshot.Expect(TEXT("A colour attribute sets a parameter"), 290, 50, FColor::Green);
	Screenshot.Expect(TEXT("SetElementMaterialColor sets a parameter"), 130, 140, FColor::Black);
	const FColor Faded = Screenshot.Get(210, 140);
	TestTrue(FString::Printf(TEXT("A number attribute sets a parameter (%s)"), *Faded.ToString()), Faded.B > 60 && Faded.B < 200 && Faded.R > 60);
	Screenshot.Expect(TEXT("A missing material draws nothing"), 290, 140, FColor::Blue);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUISvgTest, "NativeWebUI.Svg",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUISvgTest::RunTest(const FString&)
{
	// A red disc with a white ring inside, on a transparent square, 10 units wide.
	const TCHAR* Disc = TEXT("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 10 10'><circle cx='5' cy='5' r='5' fill='#ff0000'/>")
		TEXT("<circle cx='5' cy='5' r='2' fill='none' stroke='#ffffff' stroke-width='1'/></svg>");
	FFileHelper::SaveStringToFile(Disc, *(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/Disc.svg")));

	AddExpectedMessage(TEXT("Could not load SVG file"), EAutomationExpectedMessageFlags::Contains, 0);
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; background-color: #0000ff; }
		svg, div { position: absolute; top: 20px; width: 100px; height: 100px; }
		#tinted { left: 240px; decorator: svg(../Saved/NativeWebUI/Disc.svg); image-color: #00ff00; }
		</style></head><body>
		<svg src="../Saved/NativeWebUI/Disc.svg" style="left: 20px"/>
		<svg style="left: 130px" viewBox="0 0 10 10"><rect x="0" y="0" width="5" height="10" fill="#ffff00"/></svg>
		<div id="tinted"/>
		<svg src="../Saved/NativeWebUI/NoSuchFile.svg" style="left: 20px; top: 130px; height: 50px"/>
		<svg style="left: 130px; top: 130px; width: 200px; height: 60px" viewBox="0 0 200 60">
			<text x="0" y="50" font-family="Some Font" font-size="50" fill="#ffffff">HHHH</text></svg>
		</body></rml>)"));
	const FScreenshot Screenshot(*this, Widget, TEXT("Svg.png"));

	Screenshot.Expect(TEXT("A file fills its element"), 70, 30, FColor::Red);
	Screenshot.Expect(TEXT("Its transparent corner shows the background"), 23, 23, FColor::Blue);
	Screenshot.Expect(TEXT("The ring is drawn at the element's size"), 70, 50, FColor::White, 10);
	Screenshot.Expect(TEXT("Inside the ring"), 70, 70, FColor::Red);
	Screenshot.Expect(TEXT("Inline SVG"), 150, 70, FColor::Yellow);
	Screenshot.Expect(TEXT("Inline SVG, the part it leaves empty"), 210, 70, FColor::Blue);
	Screenshot.Expect(TEXT("image-color tints the decorator"), 290, 30, FColor(0, 0, 0), 3);
	Screenshot.Expect(TEXT("and white becomes the tint"), 290, 50, FColor::Green, 10);
	Screenshot.Expect(TEXT("A missing file draws nothing"), 40, 150, FColor::Blue);
	int32 TextPixels = 0;
	for (int32 X = 130; X < 330; ++X)
	{
		TextPixels += Screenshot.Get(X, 160).R > 200;
	}
	TestTrue(FString::Printf(TEXT("Text is drawn with the built-in font (%d pixels)"), TextPixels), TextPixels > 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIInspectorTest, "NativeWebUI.Inspector",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIInspectorTest::RunTest(const FString&)
{
	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	Widget->LoadMarkup(TEXT(R"(<rml><head><style>
		body { width: 400px; height: 200px; font-family: Roboto; font-size: 20px; pointer-events: none; background-color: #333333; }
		#panel { position: absolute; left: 20px; top: 20px; width: 170px; height: 60px; padding: 10px; border: 5px #333333;
			color: #ff0000; }
		#label { display: block; width: 50px; height: 24px; }
		#hidden { display: none; position: absolute; left: 280px; top: 120px; width: 100px; height: 60px; }
		</style><script>console.log("hello from the script");</script></head>
		<body><div id="panel"><span id="label" class="big">Ammo</span></div><div id="hidden"/></body></rml>)"));
	Widget->SetValue(TEXT("ammo"), MakeShared<FJsonValueNumber>(30));
	{
		const FScreenshot Plain(*this, Widget, TEXT("InspectorPlain.png"));
		Plain.Expect(TEXT("Padding before highlighting"), 30, 60, FColor(0x33, 0x33, 0x33));
	}

	FNativeWebUIInspectable* const* Found = FNativeWebUIInspector::GetViews().FindByPredicate([&](const FNativeWebUIInspectable* View) {
		Rml::ElementDocument* Document = View->GetInspectedDocument();
		return Document && Document->GetElementById("label");
	});
	if (!TestNotNull(TEXT("The widget is listed"), Found))
	{
		return false;
	}
	FNativeWebUIInspectable* View = *Found;
	Rml::ElementDocument* Document = View->GetInspectedDocument();
	Rml::Element* Panel = Document->GetElementById("panel");
	Rml::Element* Label = Document->GetElementById("label");

	// Only in this widget: in a game, the HUD may be on screen at the same position.
	const auto Pick = [&](float X, float Y) {
		FNativeWebUIInspectable* PickedView = nullptr;
		const Rml::Element* Element = FNativeWebUIInspector::FindElementAt(View->PaintGeometry.LocalToAbsolute(FVector2f(X, Y)), PickedView, View);
		return Element && PickedView == View ? FromRml(Element->GetId().empty() ? Element->GetTagName() : Element->GetId()) : FString();
	};
	TestEqual(TEXT("Picks the innermost element, although the body ignores the mouse"), Pick(40, 45), FString(TEXT("label")));
	TestEqual(TEXT("Picks its parent around it"), Pick(150, 70), FString(TEXT("panel")));
	TestEqual(TEXT("Skips hidden elements"), Pick(300, 150), FString(TEXT("body")));

	TestEqual(TEXT("Describes an element as a selector"), SNativeWebUIInspector::Describe(*Label), FString(TEXT("span#label.big")));
	const TArray<SNativeWebUIInspector::FStyle> Styles = SNativeWebUIInspector::GetStyles(*Panel);
	const SNativeWebUIInspector::FStyle* Padding = Styles.FindByPredicate([](const SNativeWebUIInspector::FStyle& Style) { return Style.Name == TEXT("padding-left"); });
	if (TestNotNull(TEXT("Lists the element's own styles"), Padding))
	{
		TestEqual(TEXT("with their values"), Padding->Value, FString(TEXT("10px")));
		TestTrue(TEXT("and the rule they come from"), Padding->Source.Contains(TEXT("#panel")));
	}
	const TArray<SNativeWebUIInspector::FStyle> Inherited = SNativeWebUIInspector::GetStyles(*Panel, Label);
	TestTrue(TEXT("Lists inherited styles"), Inherited.ContainsByPredicate([](const SNativeWebUIInspector::FStyle& Style) { return Style.Name == TEXT("color"); }));
	TestFalse(TEXT("but not those that are not inherited"), Inherited.ContainsByPredicate([](const SNativeWebUIInspector::FStyle& Style) { return Style.Name == TEXT("padding-left"); }));

	TSharedRef<SNativeWebUIInspector> Inspector = SNew(SNativeWebUIInspector);
	Inspector->Select(View, Label);
	TestTrue(TEXT("Selects a picked element"), Inspector->GetSelected() == Label && Inspector->GetView() == View);
	TestTrue(TEXT("Changes a style"), Inspector->SetStyle(TEXT("width"), TEXT("80px")));
	TestEqual(TEXT("The element has it"), FromRml(Label->GetLocalProperty("width")->ToString()), FString(TEXT("80px")));
	Inspector->SetStyle(TEXT("width"), FString());
	TestEqual(TEXT("Removing it restores the stylesheet's"), FromRml(Label->GetProperty("width")->ToString()), FString(TEXT("50px")));
	Inspector->SetValue(TEXT("ammo"), TEXT("12"));
	TestEqual(TEXT("Changes a value as JSON"), Widget->GetValue(TEXT("ammo"))->AsNumber(), 12.0);
	Inspector->SetValue(TEXT("name"), TEXT("not json"));
	TestEqual(TEXT("Text that is not JSON becomes a string"), Widget->GetValue(TEXT("name"))->AsString(), FString(TEXT("not json")));
	TestTrue(TEXT("Keeps the widget's log"), View->GetInspectedLog().Lines.ContainsByPredicate([](const FNativeWebUILog::FLine& Line) {
		return Line.Text == TEXT("hello from the script");
	}));

	// The highlight is drawn over the document: green padding, yellow border.
	FNativeWebUIInspector::SetHighlight(View, Panel);
	{
		const FScreenshot Highlighted(*this, Widget, TEXT("InspectorHighlight.png"));
		Highlighted.Expect(TEXT("Padding is green"), 30, 60, FColor(104, 131, 92), 6);
		Highlighted.Expect(TEXT("Border is yellow"), 22, 60, FColor(163, 149, 107), 6);
		Highlighted.Expect(TEXT("Content is blue"), 100, 60, FColor(84, 115, 144), 6);
		Highlighted.Expect(TEXT("Outside is unchanged"), 5, 5, FColor(0x33, 0x33, 0x33));
	}
	FNativeWebUIInspector::SetHighlight(nullptr, nullptr);

#if WITH_EDITOR
	if (GIsEditor)
	{
		const TSharedPtr<FTabSpawnerEntry> Tab = FGlobalTabmanager::Get()->FindTabSpawnerFor(FNativeWebUIInspector::TabName);
		const TSharedRef<FWorkspaceItem> Debug = WorkspaceMenu::GetMenuStructure().GetDeveloperToolsDebugCategory();
		TestTrue(TEXT("The inspector is in Tools > Instrumentation > Debug"), Tab.IsValid() && Tab->GetParent() == Debug);
	}
#endif

	FNativeWebUIInspector::StartPicking([](FNativeWebUIInspectable*, Rml::Element*) {});
	TestTrue(TEXT("Picking starts"), FNativeWebUIInspector::IsPicking());
	FNativeWebUIInspector::StopPicking();
	TestFalse(TEXT("and stops"), FNativeWebUIInspector::IsPicking());
	return true;
}
#endif

#endif
