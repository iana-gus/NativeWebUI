# Input

This page explains how a Native Web UI screen receives the mouse, keyboard and gamepad, how to set that up with Blueprints only or
with C++ only, and the path that input takes from the player to your game code. For everything else, see the [guide](guide.md).

In short: the widget takes part in Unreal's input like any other widget. Give it focus, and the mouse, keyboard and gamepad work.
Enhanced Input decides which keys and buttons navigate, accept, go back and send named events to the document, through a data
asset that names the input actions. The player's own key remapping applies to menus too.

1. [What the widget does](#what-the-widget-does)
2. [Focus and input modes](#focus-and-input-modes)
3. [Setting up with Blueprints only](#setting-up-with-blueprints-only)
4. [Setting up with C++ only](#setting-up-with-c-only)
5. [Choosing the keys and buttons](#choosing-the-keys-and-buttons)
6. [More buttons](#more-buttons)
7. [Following the selection](#following-the-selection)
8. [Left and right on a setting](#left-and-right-on-a-setting)
9. [The full data flow](#the-full-data-flow)
10. [Troubleshooting](#troubleshooting)

## What the widget does

| Input | What happens |
|---|---|
| Mouse | Hovering, pressing, clicking, double clicks and dragging go to the element under the pointer. The wheel scrolls elements with `overflow: auto`. A hidden cursor hovers nothing |
| Typed text | Goes to the selected text field, including text from input methods for Chinese, Japanese and Korean |
| Keys | Arrows, Tab, Enter, Space, Escape, Backspace, Delete, Insert, Home, End, Page Up and Page Down go to the document. With Ctrl, A, C, V, X, Y and Z select, copy, paste, cut, redo and undo in text fields |
| Navigation: arrow keys, D-pad, left stick | Selects the nearest element in that direction. A selected slider moves instead, and a selected text field is left. Left and right on an element styled `nav-adjust: horizontal` call **On Element Adjusted** instead |
| **Accept**: the gamepad's accept button | Clicks the selected element, as Enter does |
| **Back**: Escape, the gamepad's back button | Sends a `cancel` event to the selected element. React's `onCancel` receives it |

The last three rows are Slate's navigation, which every Unreal widget uses. The keys that produce them are those mapped in Enhanced
Input to the [input asset](#choosing-the-keys-and-buttons)'s actions. The plugin's own asset maps Unreal's usual keys: the accept
button is the bottom face button (A, Cross) and the back button is the right face button (B, Circle), swapped on platforms where
that is the convention. Slate also handles the stick's dead zone and repeats a direction while it is held. Holding the accept or
back button does not repeat it, as with Unreal's buttons, so the key that opens a menu cannot close it again while it is held.

When the document has nothing in the direction the player pressed, the widget's **Navigation** rules decide, as for any widget.
**Stop** keeps the selection where it is. **Escape**, the default, moves Unreal's focus to the next widget in that direction, so a
document can sit beside ordinary UMG widgets in one menu.

Anything the document does not use continues as usual: to the widgets around it, in **On Key Down**, and then to the game. That
includes clicks where there is no UI, **Back** when no script handles `cancel`, and buttons the document has no use for, such as
the shoulder buttons, F-keys and letters outside text fields. Keys that navigate, such as the D-pad and the arrow keys, are the
exception: the widget turns them into Slate's navigation, as every widget that can have focus does, so the **Navigation** rules
above decide even when no widget around the document can have focus, as in CommonUI's screens.

### Escape in Play in Editor

In Play in Editor, Escape is the editor's **Stop** key, so it ends the session before the game sees it. The editor checks the
keys as they are, so Shift+Escape reaches the game, and so does Escape in a standalone game or a packaged build. To test a menu
that opens or closes with Escape, either press Shift+Escape, map a second key such as P to the same input action, as the demo's
`Content/Input/IMC_Game` does, or change **Stop** under **Editor Preferences > General > Keyboard Shortcuts > Play World (PIE/SIE)**.

## Focus and input modes

Keys and gamepad buttons go to the widget with Unreal's keyboard focus, and the player controller's input mode decides whether the
game's input actions run as well:

| Input mode | Keys and buttons reach | Use for |
|---|---|---|
| **Game Only** | The game only | A HUD that is only looked at |
| **UI Only** | The focused widget and the widgets around it. Input actions do not run, but the input asset's **Events** still reach the document | Menus |
| **Game and UI** | The focused widget first. What it does not use goes on to the game's input actions | A HUD with buttons, or a menu that should not stop the game's input |

Give focus to the Native Web UI widget itself, not to the Widget Blueprint around it, just as you would focus a button.

## Setting up with Blueprints only

### A HUD

A HUD that shows information needs no input setup.

1. Show the Widget Blueprint with **Create Widget** and **Add to Viewport**, for example in the player controller's **Begin Play**.
2. If the player should click the HUD's buttons, use **Set Input Mode Game and UI** and **Set Show Mouse Cursor** while they do.
3. Let clicks on empty parts of the screen reach the game, in the stylesheet:

   ```css
   body { pointer-events: none; }
   button, input, select { pointer-events: auto; }
   ```

### A menu

1. In the Widget Blueprint, select the `WebUI` widget and set every direction of its **Navigation** to **Stop**, so that the
   selection stays in the menu.
2. In the markup, give the first button `autofocus`, or `autoFocus` in React, so that the gamepad has a starting point.
3. **Open the menu** from an input action:
   1. Make an input action, such as `IA_Menu`, and map Escape and **Gamepad Special Right** to it in a mapping context of your
      game's, such as `IMC_Game`.
   2. In the player controller's **Begin Play**, call **Add Mapping Context** on **Enhanced Input Local Player Subsystem** with
      `IMC_Game`.
   3. Add the **IA_Menu** event to the player controller's graph and, from **Started**, continue below.
   4. **Create Widget** with your Widget Blueprint, and **Add to Viewport**.
   5. **Set Input Mode UI Only**, with the Widget Blueprint's `WebUI` widget as **In Widget to Focus**.
   6. **Set Show Mouse Cursor** to true, and **Set Game Paused** to true if the game should stop.
4. **React to the menu**: in the Widget Blueprint's **Graph**, select `WebUI` and add **On UI Event** from the **Events** section of
   its details. Switch on the event name, for example with **Switch on String**, and close the menu on `resume`.
5. **Close the menu**: **Remove from Parent**, **Set Input Mode Game Only**, **Set Show Mouse Cursor** to false, and
   **Set Game Paused** to false.

The mouse, keyboard and gamepad now all work in the menu, with the plugin's input asset.

`IA_Menu` does not run while the menu is open, because **UI Only** mode stops input actions. To close the menu with the same
keys:

- **Back**, such as Escape: handle `cancel` in the menu's first page, with `onCancel={() => sendEvent("resume")}` in React.
- **The menu button**: make your own [input asset](#your-own-keys), add `IA_Menu` to its **Events** as `toggleMenu`, and send
  `resume` from `onToggleMenu`. The demo does this with `togglePause`.

## Setting up with C++ only

Add `NativeWebUI`, `UMG`, `Slate`, `SlateCore`, `InputCore` and `EnhancedInput` to your module's dependencies, and `Json` if you
set values.

### A menu widget

This User Widget creates its Native Web UI widget in code, so it needs no Widget Blueprint.

```cpp
// MyMenu.h
#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"

#include "MyMenu.generated.h"

class UNativeWebUIWidget;

UCLASS()
class UMyMenu : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Lets other code, such as input actions, send events to the menu. */
	bool SendEvent(const FString& Name);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleUIEvent(const FString& EventName);

	UPROPERTY()
	TObjectPtr<UNativeWebUIWidget> Document;
};
```

```cpp
// MyMenu.cpp
#include "MyMenu.h"

#include "Blueprint/WidgetTree.h"
#include "GameFramework/PlayerController.h"
#include "NativeWebUIWidget.h"

TSharedRef<SWidget> UMyMenu::RebuildWidget()
{
	if (!Document)
	{
		Document = WidgetTree->ConstructWidget<UNativeWebUIWidget>();
		Document->DocumentPath = TEXT("/Game/UI/Menu/Menu.rml");
		Document->OnUIEvent.AddDynamic(this, &UMyMenu::HandleUIEvent);
		// Keeps the selection in the menu at its edges.
		Document->SetAllNavigationRules(EUINavigationRule::Stop, NAME_None);
		WidgetTree->RootWidget = Document;
	}
	return Super::RebuildWidget();
}

void UMyMenu::NativeConstruct()
{
	Super::NativeConstruct();
	APlayerController* Player = GetOwningPlayer();
	Player->SetPause(true);
	Player->SetShowMouseCursor(true);
	// Focus the Native Web UI widget, not this one, so that it receives keys and gamepad buttons.
	Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Document->GetCachedWidget()));
}

void UMyMenu::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->SetPause(false);
		Player->SetShowMouseCursor(false);
		Player->SetInputMode(FInputModeGameOnly());
	}
	Super::NativeDestruct();
}

bool UMyMenu::SendEvent(const FString& Name)
{
	return Document && Document->SendEvent(Name);
}

void UMyMenu::HandleUIEvent(const FString& EventName)
{
	// Runs on the widget's next tick, when no script is running, so it may remove the menu. The document sends "resume" from its
	// Resume button, from onCancel on its first page, and from the input asset's Events.
	if (EventName == TEXT("resume"))
	{
		RemoveFromParent();
	}
}
```

Open it from the player controller with an input action. Keep the menu in a `UPROPERTY` if it should remember what was set in it.
`MenuContext` and `MenuAction` are `UPROPERTY(EditAnywhere)` members, set in a Blueprint subclass or loaded in the constructor:

```cpp
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"

void AMyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(MenuContext, 0);
	}
}

void AMyPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AMyPlayerController::OpenMenu);
	}
}

void AMyPlayerController::OpenMenu()
{
	if (!Menu)
	{
		Menu = CreateWidget<UMyMenu>(this);
	}
	if (!Menu->IsInViewport())
	{
		Menu->AddToViewport(10);
	}
}
```

The demo's pause menu, `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp`, works this way.

To change which keys and buttons navigate, accept, go back and send events, use an [input asset](#choosing-the-keys-and-buttons)
rather than code.

### Slate

`SNativeWebUI` answers keys, navigation, **Accept** and **Back** itself. Give it focus with
`FSlateApplication::Get().SetUserFocus`. At the document's edges, navigation goes on to the widgets around it, as for any Slate
widget without navigation rules. To keep the selection inside, put it in a widget of your own whose `OnNavigation` returns
`FNavigationReply::Stop()`.

## Games that use CommonUI

CommonUI turns the gamepad's accept button into a mouse click at the middle of the focused widget, so that a gamepad can press any
button. For a document, the middle is rarely the selected element. The **Native Web UI for CommonUI** plugin leaves the button to a
focused document, which clicks its selected element. Other widgets keep CommonUI's click, and an action bound to the button on the
active CommonUI screen still comes first. Games without CommonUI do not need the plugin.

1. Unpack the `NativeWebUICommonUI` zip from the GitHub release into your project's `Plugins` folder. To use the latest source
   instead, copy `Plugins/NativeWebUICommonUI` there. The plugin is only on GitHub, not on Fab, because it turns on CommonUI,
   which games without CommonUI do not want. It works with Native Web UI from Fab too, which Unreal installs in the engine.
2. Turn on **Native Web UI for CommonUI** in **Edit > Plugins** and restart the editor. This also turns on CommonUI.

CommonUI then uses the plugin's action router, `UNativeWebUIActionRouter`, in place of its own. If your game has its own router, a
class derived from `UCommonUIActionRouterBase`, CommonUI uses that one instead and the plugin's stays out of the way; the log says
so under `LogNativeWebUICommonUI`. Then either derive your router from `UNativeWebUIActionRouter`, or make the plugin's cursor in
your router's `MakeAnalogCursor`:

```cpp
#include "NativeWebUIAnalogCursor.h"

TSharedRef<FCommonAnalogCursor> UMyActionRouter::MakeAnalogCursor() const
{
	// With a cursor class of your own: TNativeWebUIAnalogCursor<FMyAnalogCursor>
	return FCommonAnalogCursor::CreateAnalogCursor<TNativeWebUIAnalogCursor<>>(*this);
}
```

Either way, add `NativeWebUICommonUI` to your module's dependencies in its `.Build.cs`.

When the button is held or released, it goes where the press went, even if the press moved the focus to or from a document.

While the player uses a gamepad, CommonUI also hides the cursor and moves it to the middle of the focused widget. A document ignores
the moves of a hidden cursor, with or without the plugin, so the middle of the page shows no `:hover`, and
[On Element Focused](#following-the-selection) does not report it.

## Choosing the keys and buttons

The keys come from **Enhanced Input**. A **Native Web UI Input** data asset names the input actions that accept, go back, move the
selection and send events, and a mapping context that maps keys to them. While the game runs, the plugin adds that mapping context
to each local player and asks Enhanced Input which keys each action has. So the player's own key remapping, and the game's own
mapping contexts, apply to menus too, and the UI follows when the mappings change.

The plugin comes with an asset, `/NativeWebUI/Input/DA_NativeWebUIInput`, which Project Settings uses until you choose another.
Its mapping context, `IMC_NativeWebUI`, has Unreal's usual keys:

| Action | What it does | Keys in `IMC_NativeWebUI` |
|---|---|---|
| `IA_UIAccept` | Clicks the selected element | Enter, Space Bar, Virtual Gamepad Accept |
| `IA_UIBack` | Sends `cancel` to the selected element | Escape, Virtual Gamepad Back |
| `IA_UIUp`, `IA_UIDown`, `IA_UILeft`, `IA_UIRight` | Move the selection | The arrow keys, the D-pad, and the left stick |

**Virtual Gamepad Accept** and **Virtual Gamepad Back** are the platform's usual buttons: the bottom and right face buttons on most
platforms, swapped where that is the convention. Map them rather than a face button, unless the game should ignore the
convention. To see the plugin's assets in the Content Browser, turn on **Settings > Show Plugin Content**.

### Your own keys

1. Make a mapping context, or copy `IMC_NativeWebUI`, and map the keys you want to the actions. You can make your own actions too.
   Turn off **Consume Input** on each UI action (it is labelled **Consume Lower Priority Enhanced Input Mappings**), so that it
   never hides one of the game's mappings of the same key.
2. In the Content Browser, choose **Add > Miscellaneous > Data Asset**, then **Native Web UI Input**, and fill it in:

   | Setting | What it does |
   |---|---|
   | **Mapping Context** | Added to each local player while the game runs |
   | **Mapping Context Priority** | 1000 by default, above the game's contexts, so that no game mapping hides a key from the UI |
   | **Accept**, **Back** | The actions that click the selected element and send `cancel` |
   | **Up**, **Down**, **Left**, **Right** | The actions that move the selection. A stick axis mapped to them moves it too, repeating while it is held: an X axis to **Left** or **Right**, a Y axis to **Up** or **Down**, or a 2D stick to any of them |
   | **Tab Navigates** | Tab selects the next element and Shift+Tab the previous one |
   | **Events** | An action and a name: the action's keys send that event to the document, as **Send UI Event** does. The action can be one of the game's own, from any mapping context |

3. Use it in one of two places, or both:
   - **For the whole game**: **Project Settings > Plugins > Native Web UI > Default Input**. While the game runs, it becomes each
     player's Slate navigation config, so ordinary UMG widgets follow it too. The editor's own windows keep their keys, and Unreal's
     defaults return when the game ends. Clear the setting to keep Unreal's defaults and add no mapping context. The asset is cooked
     with the game.
   - **For one widget**: the Native Web UI widget's **Input** setting in the Widget Blueprint, or **Set UI Input** at run time. It
     applies while that widget has focus, instead of the project's asset, and only to that player. Its mapping context is added to
     the player the first time.

The demo's `Content/UI/DA_UIInput` uses the plugin's actions and mapping context, and adds the game's `IA_Pause` to **Events** as
`togglePause`: P and the gamepad's menu button close the pause menu they open. Escape, also mapped to `IA_Pause`, is **Back**
first, so it goes back a page.

Some things do not change with the asset:

- Inside a document, the arrow keys and Tab work as in a web page whatever the mappings say, and text fields keep the keys they use.
  The direction actions add keys for moving the selection, and decide which keys leave the document at its edges.
- In a text field, a key that types a character types it, even if it is mapped to **Accept**, **Back** or an **Events** action.
- Holding an **Accept**, **Back** or **Events** key does not repeat it.
- Only the keys count, not the actions' triggers and modifiers. The UI receives keys from Slate, also in **UI Only** mode, where
  Enhanced Input does not run, and looks up which action they belong to.

Without a player, as in editor tools and Editor Utility Widgets, a widget's own asset uses the keys in its mapping context
directly.

The C++ class is `UNativeWebUIInputConfig` in `NativeWebUIInputConfig.h`. `GetKeys` returns the keys of an action for a player,
and `MakeNavigationConfig` turns the asset into a Slate `FNavigationConfig`, for code that sets Slate's navigation config itself.

## More buttons

The document has no use for most buttons, such as the shoulder buttons. Those reach the widgets around it and then the game, so
you can handle them as usual. To tell the document about one, add its input action to the input asset's **Events** with a name of
your choice, such as `nextTab`. React's `onNextTab` and a script's `addEventListener("nextTab", ...)` receive it, whichever key the
player has mapped to the action. If no script does, the key goes on to the game. This works in **UI Only** mode too.

When the game decides, rather than an input action, call **Send UI Event** with the name instead: from an Enhanced Input action's
event, from the Widget Blueprint's **On Key Down**, or after anything that happens in the game.

- The event goes to the selected element, or to the document if nothing is selected, and travels up through its ancestors. Only
  the innermost script listener receives it, and **Send UI Event** returns true. It returns false if no script listened.
- Names are not case-sensitive, and events carry no value: set one with **Set UI Value** first if needed.
- Input action events only run in **Game and UI** mode, need **Trigger when Paused** if the game is paused, and should use
  **Started**, or a **Pressed** trigger, so that holding the button sends one event. The input asset's **Events** have none of
  these limits.

## Following the selection

**On Element Focused** tells the game which element the player is on, with no script in the page. It runs when the selection moves
to an element, or when the mouse moves onto one, and gives:

- **Element Id**: the element's id, or that of its nearest ancestor with one, as **On Element Clicked** gives.
- **Cause**: why it ran.

  | Cause | When |
  |---|---|
  | **Navigation** | The arrow keys, Tab, the D-pad or the stick moved the selection, as the input asset maps them |
  | **Mouse** | The mouse moved onto the element, or a click or a touch selected it |
  | **Script** | A script selected it, with `focus()` or React's `autoFocus` once the page has loaded. Also when the page moves the selection itself, as when the selected element is removed |
  | **Load** | The page selected it as it loaded, with `autofocus` or a script |

A game typically plays its focus sound for **Navigation** and **Mouse**, and makes a list item the current one, to show its
description, for any cause. **Load** lets a screen that selects its first button by itself stay silent.

What counts:

- Only elements that the selection can reach: those with `tab-index: auto`, which `Base.rcss` gives buttons and form fields. A
  panel or label with an id is never reported, and moving within a button, as onto its text, is not a new element.
- The mouse counts only when it moves. Content that scrolls or moves under a resting mouse, as a list does when the keys move the
  selection, reports nothing until the mouse moves again. A hidden cursor reports nothing, such as the one CommonUI keeps in the
  middle of the page while the player uses a gamepad.
- A click on the element that the mouse is on selects it, but it was already reported when the mouse reached it, so it is not
  reported again.
- The selection moving to an element that cannot be reported, or to nothing, reports nothing.

The event runs on the widget's next tick, when no script is running, so its handler may remove the widget. That way it also reaches
handlers bound after the widget was created, as in **Event Construct**, with the element that the page selected as it loaded.

In C++, bind it as the menu above binds **On UI Event**. `HandleElementFocused` is a `UFUNCTION()`, as `HandleUIEvent` is, and
`FocusSound` a `USoundBase` property:

```cpp
#include "Kismet/GameplayStatics.h"

Document->OnElementFocused.AddDynamic(this, &UMyMenu::HandleElementFocused);

void UMyMenu::HandleElementFocused(const FString& ElementId, ENativeWebUIFocusCause Cause)
{
	if (Cause == ENativeWebUIFocusCause::Navigation || Cause == ENativeWebUIFocusCause::Mouse)
	{
		UGameplayStatics::PlaySound2D(this, FocusSound);
	}
}
```

`SNativeWebUI` has the same event, `OnElementFocused`. The cause is `ENativeWebUIFocusCause`, in `NativeWebUIEvents.h`.

## Left and right on a setting

A menu's settings often change with left and right, as *Difficulty: < Normal >*, while up and down move between them. Give such an
element `nav-adjust: horizontal` in the stylesheet:

```css
.option { nav-adjust: horizontal; }
```

Left and right on the selected element then call **On Element Adjusted** instead of moving the selection, with:

- **Element Id**: the element's id, or that of its nearest ancestor with one, as **On Element Clicked** gives.
- **Direction**: **Left** or **Right**.

The game changes the setting, and sets the value that the element shows with **Set UI Value**.

- The arrow keys, the D-pad and the left stick adjust, as the input asset maps them. Held, they repeat as they would move the
  selection: the platform repeats a held key or D-pad button, and Slate a held stick, faster the further it is pushed.
- The property belongs to the element that the selection reaches, usually a button, and is not inherited. `none` is the default.
- Up and down still move the selection, and elements without the property navigate as before.
- Text fields keep left and right for their cursor, and sliders (`<input type="range">`) for their value, with or without it.
- A script's own key listener on the element, such as React's `onKeyDown`, has the key first, and can stop it.
- An element with the property keeps the selection even if neither it nor an ancestor has an id, but then nothing is reported.
- The mouse does not adjust. For it, add arrows with ids of their own, which **On Element Clicked** reports.

The event runs during the key press, the same frame, as **On Element Clicked** does.

In C++, bind it as **On Element Focused** above. `HandleElementAdjusted` is a `UFUNCTION()`, and `Difficulty` an `int32` member:

```cpp
#include "Dom/JsonValue.h"

Document->OnElementAdjusted.AddDynamic(this, &UMyMenu::HandleElementAdjusted);

void UMyMenu::HandleElementAdjusted(const FString& ElementId, ENativeWebUIAdjustDirection Direction)
{
	if (ElementId == TEXT("difficulty"))
	{
		Difficulty = FMath::Clamp(Difficulty + (Direction == ENativeWebUIAdjustDirection::Right ? 1 : -1), 0, 2);
		Document->SetValue(TEXT("difficulty"), MakeShared<FJsonValueNumber>(Difficulty));
	}
}
```

`SNativeWebUI` has the same event, `OnElementAdjusted`. The direction is `ENativeWebUIAdjustDirection`, in `NativeWebUIEvents.h`.

## The full data flow

```mermaid
flowchart TD
    Player([Player]) --> Slate[Slate]
    Mappings["Enhanced Input mappings<br/>of the input asset's actions"] -->|"navigation config, Events"| Slate
    Slate -->|mouse, keys, typed text| Widget[Native Web UI widget]
    Slate -->|"navigation, Accept, Back"| Widget
    Widget --> RmlUi[Document]
    RmlUi -->|click, change, cancel, ...| Scripts[Scripts and React handlers]
    RmlUi -->|click on an element with an id| Clicked[On Element Clicked]
    RmlUi -->|"selection or mouse on an element with an id, next tick"| Focused[On Element Focused]
    RmlUi -->|"left or right on an element with nav-adjust"| Adjusted[On Element Adjusted]
    RmlUi -->|fields with data-value| Values[(Values)]
    Widget -->|"input the document did not use"| Around["On Key Down of the widgets around it,<br/>then the game's input"]
    Around -->|Send UI Event| Widget
    Scripts -->|sendEvent| Queue[Waiting events]
    Queue -->|next tick, value stored first| UIEvent[On UI Event]
    UIEvent --> Game([Your game code])
    Clicked --> Game
    Focused --> Game
    Adjusted --> Game
    Values -->|Get UI Value| Game
    Game -->|Set UI Value| Values
    Values -->|next tick| RmlUi
```

### From the player to the document

1. **Unreal reads the device** and Slate sends the event to the widget with keyboard focus, or for the mouse, to the widget under
   the cursor.
2. **Keys the document uses** go to it as keys, as in a web page: the arrows, Tab, Enter, Space, Escape and the editing keys. Text
   fields keep the keys they use.
3. **Slate's navigation config turns the remaining input into navigation and actions**, as it does for every widget. While the game
   runs, the plugin makes it from the input asset: each key that Enhanced Input maps to one of the asset's actions, for that player.
   - **Back**, from a key mapped to the **Back** action, sends `cancel` to the selected element before anything else. If a script
     handles it, the key goes no further.
   - **Accept**, from a key mapped to the **Accept** action, presses Enter for the selected element, which clicks it.
   - **Navigation**, from a key or stick mapped to a direction action, moves the selection in the document. If there is nothing in
     that direction, the widget's **Navigation** rules decide.
   - **Events**: a key mapped to an action in the asset's **Events** sends its event to the selected element. If no script handles
     it, it goes on.
4. **The document responds.** RmlUi moves the selection to the nearest element with `nav: auto`, moves a selected slider, or clicks
   an element with `tab-index: auto`. A mouse press and release on the same element clicks it. Left and right on an element styled
   `nav-adjust: horizontal` do not move the selection: step 6 reports them.
5. **What the document did not use bubbles up** to the widgets around it, in **On Key Down**, and then to the game, as with any
   widget. Keys that navigate do not: the widget turns them into navigation, which step 3 describes.

### Inside the document

6. **The event travels up.** RmlUi sends `click`, `change`, `cancel` or another event to its element and then to each ancestor.
   - **Scripts and React** receive it through `addEventListener` and `on...` handlers. For `cancel` and events sent with
     **Send UI Event**, the first script listener stops it.
   - **The widget's click listener** reports a `click` through **On Element Clicked** straight away, with the id of the clicked
     element or of its nearest ancestor that has one.
   - **The widget's key listener** takes left and right on a selected element styled `nav-adjust: horizontal`, before RmlUi would
     navigate with them, and reports them through **On Element Adjusted** straight away, as
     [Left and right on a setting](#left-and-right-on-a-setting) describes.
   - **The widget notes where the selection and the mouse are.** When either reaches another element, it reports that element
     through **On Element Focused** at its next tick, as [Following the selection](#following-the-selection) describes.
7. **Fields change values.** A field with `data-value` or `data-checked` stores its new value at once.

### From the document to the game

8. **Scripts send events.** `sendEvent("resume")` in React, or `ui.sendEvent` in a plain script, adds the event and its value to a
   queue.
9. **The widget delivers them on its next tick.** It stores each event's value under the event's name, then calls **On UI Event**.
   No script is running then, so the handler may remove the widget.

### From the game to the document

10. **Set UI Value** stores a value at once. The document shows it on its next tick: markup through `{{...}}` and `data-*`
    attributes, scripts through a `valuechange` event, and React through `useValue`.
11. **Set Element Text**, **Set Element Class** and **Set Element Style** change an element at once.
12. **Send UI Event** runs the document's handlers at once, as in step 6, and returns whether a script received it.

### Timing

| From | To | When |
|---|---|---|
| Player | Document | The same frame |
| Document click | **On Element Clicked** | The same frame, during the click |
| Selection or mouse reaches an element | **On Element Focused** | The next tick of the widget |
| Left or right on an element with `nav-adjust` | **On Element Adjusted** | The same frame, during the key press |
| Script `sendEvent` | **On UI Event** | The next tick of the widget |
| Field with `data-value` | **Get UI Value** | At once |
| **Set UI Value** | What the document shows | The next tick of the widget |
| **Send UI Event** | Scripts | At once, before the function returns |

## Troubleshooting

| Problem | Look at |
|---|---|
| No keys or gamepad buttons reach the document | The Native Web UI widget, not the Widget Blueprint, must be **In Widget to Focus** |
| The gamepad does nothing until the mouse is used | Nothing is selected. Give the first button `autofocus` |
| With CommonUI, the accept button clicks the wrong element or the middle of the menu | Turn on **Native Web UI for CommonUI**. See [Games that use CommonUI](#games-that-use-commonui) |
| The D-pad or arrow keys move focus out of the menu | Set the Native Web UI widget's **Navigation** to **Stop** |
| A focus sound plays when a menu opens | **On Element Focused** reports the button that the menu selects as it opens, with **Load**. Play the sound for **Navigation** and **Mouse** only |
| **On Element Focused** never reports an element | The element, or an ancestor, needs an id, and the element needs `tab-index: auto`, which buttons and form fields have in `Base.rcss`. The mouse counts only while the cursor shows and moves |
| Left and right move the selection away from a setting | Give the setting's element `nav-adjust: horizontal`. See [Left and right on a setting](#left-and-right-on-a-setting) |
| **On Element Adjusted** never runs | The selected element itself needs `nav-adjust: horizontal`, which is not inherited, and it or an ancestor needs an id. Text fields and sliders keep their keys |
| An element cannot be reached with the gamepad | Give it `tab-index: auto; nav: auto` in the stylesheet. `Base.rcss` gives it to buttons and form fields |
| **On Key Down** does not see a button | The document used it. Only what the document does not use bubbles up, and keys that navigate never do: they become navigation |
| Input actions do not run while the menu is open | **UI Only** mode stops them. Add the action to the input asset's **Events** to send it to the document, or use **Game and UI**, with **Trigger when Paused** if the game is paused |
| A script does not react to a key or button | Only the keys and navigation listed in [What the widget does](#what-the-widget-does) reach the document. Add an action for the others to the input asset's **Events**, or send them with **Send UI Event** |
| Escape ends Play in Editor | Escape is the editor's **Stop** key. See [Escape in Play in Editor](#escape-in-play-in-editor) |
| The menu closes when Escape is pressed again | Expected: Escape is **Back**, and the menu's first page goes back by closing. Holding the key that opened it does not close it |
| The mouse cursor appears, but the menu does not | Read the log for `LogNativeWebUI` errors about the document or its script. Check that the Widget Blueprint is added to the viewport above the HUD, with a higher **Z Order** |
| Accept and back are the wrong way round for a platform | Virtual Gamepad Accept and Back follow the platform. Map the buttons you want in [your own mapping context](#your-own-keys) |
| A mapped key does nothing in the UI | In a text field, keys that type characters type them. The arrow keys and Tab are the document's own. Check that the asset names the action, and that the key is mapped to it in a context the player has. A higher-priority context whose action consumes input hides the key: raise **Mapping Context Priority**, or turn off **Consume Input** on that action |
| The UI keeps the old keys after the player remaps one | The new key must be mapped in a context the player has, through Enhanced Input. The UI updates when Enhanced Input rebuilds the player's mappings |
| A game action stops working while the game runs | A UI action with **Consume Input** on hides lower-priority mappings of the same key. Turn it off on the UI actions |
