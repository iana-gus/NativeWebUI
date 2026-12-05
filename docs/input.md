# Input

This page explains how a Native Web UI screen receives the mouse, keyboard and gamepad, how to set that up with Blueprints only or
with C++ only, and the path that input takes from the player to your game code. For everything else, see the [guide](guide.md).

In short: the widget takes part in Unreal's input like any other widget. Give it focus, and the mouse, keyboard and gamepad work.
Unreal's own settings decide which buttons navigate, accept and go back.

1. [What the widget does](#what-the-widget-does)
2. [Focus and input modes](#focus-and-input-modes)
3. [Setting up with Blueprints only](#setting-up-with-blueprints-only)
4. [Setting up with C++ only](#setting-up-with-c-only)
5. [More buttons](#more-buttons)
6. [The full data flow](#the-full-data-flow)
7. [Troubleshooting](#troubleshooting)

## What the widget does

| Input | What happens |
|---|---|
| Mouse | Hovering, pressing, clicking, double clicks and dragging go to the element under the pointer. The wheel scrolls elements with `overflow: auto` |
| Typed text | Goes to the selected text field, including text from input methods for Chinese, Japanese and Korean |
| Keys | Arrows, Tab, Enter, Space, Escape, Backspace, Delete, Insert, Home, End, Page Up and Page Down go to the document. With Ctrl, A, C, V, X, Y and Z select, copy, paste, cut, redo and undo in text fields |
| Navigation: D-pad, left stick | Selects the nearest element in that direction. A selected slider moves instead, and a selected text field is left |
| **Accept**: the gamepad's accept button | Clicks the selected element, as Enter does |
| **Back**: Escape, the gamepad's back button | Sends a `cancel` event to the selected element. React's `onCancel` receives it |

The last three rows are Slate's navigation, which every Unreal widget uses. Slate's navigation config decides which buttons
produce them; by default, the accept button is the bottom face button (A, Cross) and the back button is the right face button
(B, Circle), swapped on platforms where that is the convention. Slate also handles the stick's dead zone and repeats a direction
while it is held. Holding the accept or back button does not repeat it, as with Unreal's buttons, so the key that
opens a menu cannot close it again while it is held.

When the document has nothing in the direction the player pressed, the widget's **Navigation** rules decide, as for any widget.
**Stop** keeps the selection where it is. **Escape**, the default, moves Unreal's focus to the next widget in that direction, so a
document can sit beside ordinary UMG widgets in one menu.

Anything the document does not use continues as usual: to the widgets around it, in **On Key Down**, and then to the game. That
includes clicks where there is no UI, **Back** when no script handles `cancel`, and buttons the document has no use for, such as
the shoulder buttons, F-keys and letters outside text fields.

### Escape in Play in Editor

In Play in Editor, Escape is the editor's **Stop** key, so it ends the session before the game sees it. The editor checks the
keys as they are, so Shift+Escape reaches the game, and so does Escape in a standalone game or a packaged build. To test a menu
that opens or closes with Escape, either press Shift+Escape, bind a second key such as P to the same action, or change **Stop**
under **Editor Preferences > General > Keyboard Shortcuts > Play World (PIE/SIE)**.

## Focus and input modes

Keys and gamepad buttons go to the widget with Unreal's keyboard focus, and the player controller's input mode decides whether the
game's input actions run as well:

| Input mode | Keys and buttons reach | Use for |
|---|---|---|
| **Game Only** | The game only | A HUD that is only looked at |
| **UI Only** | The focused widget and the widgets around it. Input actions do not run | Menus |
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
3. **Open the menu**, for example from an input action in the player controller:
   1. **Create Widget** with your Widget Blueprint, and **Add to Viewport**.
   2. **Set Input Mode UI Only**, with the Widget Blueprint's `WebUI` widget as **In Widget to Focus**.
   3. **Set Show Mouse Cursor** to true, and **Set Game Paused** to true if the game should stop.
4. **React to the menu**: in the Widget Blueprint's **Graph**, select `WebUI` and add **On UI Event** from the **Events** section of
   its details. Switch on the event name, for example with **Switch on String**, and close the menu on `resume`.
5. **Close the menu**: **Remove from Parent**, **Set Input Mode Game Only**, **Set Show Mouse Cursor** to false, and
   **Set Game Paused** to false.

The mouse, keyboard and gamepad now all work in the menu, with no key mapping.

To close the menu with the back button when the document does not use it, for example on its first page, override
**On Key Down** in the Widget Blueprint. **Back** reaches it only when no script handled `cancel`. If **Get Key** of
**In Key Event** is **Escape** or **Gamepad Face Button Right**, the default back buttons, close the menu and return **Handled**;
otherwise return **Unhandled**.

## Setting up with C++ only

Add `NativeWebUI`, `UMG`, `Slate`, `SlateCore` and `InputCore` to your module's dependencies, and `Json` if you set values.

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
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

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
#include "Framework/Application/SlateApplication.h"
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

FReply UMyMenu::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// Only what the document did not use arrives here. Back means no script went back, so the menu closes.
	if (FSlateApplication::Get().GetNavigationActionFromKey(Event) == EUINavigationAction::Back)
	{
		RemoveFromParent();
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Gamepad_RightShoulder || Event.GetKey() == EKeys::Gamepad_LeftShoulder)
	{
		SendEvent(Event.GetKey() == EKeys::Gamepad_RightShoulder ? TEXT("nextTab") : TEXT("previousTab"));
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

bool UMyMenu::SendEvent(const FString& Name)
{
	return Document && Document->SendEvent(Name);
}

void UMyMenu::HandleUIEvent(const FString& EventName)
{
	// Runs on the widget's next tick, when no script is running, so it may remove the menu.
	if (EventName == TEXT("resume"))
	{
		RemoveFromParent();
	}
}
```

Open it from the player controller. Keep it in a `UPROPERTY` if it should remember what was set in it:

```cpp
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

### Changing which buttons do what

Slate's navigation config applies to every widget in the game, this one included. To change it, derive from `FNavigationConfig`
and give an instance to Slate when the game starts, for example in your game module's `StartupModule` or your game instance's
`Init`:

```cpp
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"

class FMyNavigationConfig : public FNavigationConfig
{
public:
	FMyNavigationConfig()
	{
		// The top face button accepts too, and Tab does not navigate.
		KeyActionRules.Emplace(EKeys::Gamepad_FaceButton_Top, EUINavigationAction::Accept);
		bTabNavigation = false;
	}
};

void SetUpNavigation()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetNavigationConfig(MakeShared<FMyNavigationConfig>());
	}
}
```

### Slate

`SNativeWebUI` answers keys, navigation, **Accept** and **Back** itself. Give it focus with
`FSlateApplication::Get().SetUserFocus`. At the document's edges, navigation goes on to the widgets around it, as for any Slate
widget without navigation rules. To keep the selection inside, put it in a widget of your own whose `OnNavigation` returns
`FNavigationReply::Stop()`.

## More buttons

The document has no use for most buttons, such as the shoulder buttons. Those reach the widgets around it and then the game, so
you can handle them as usual. To tell the document about one, call **Send UI Event** with a name of your choice, such as `nextTab`.
React's `onNextTab` and a script's `addEventListener("nextTab", ...)` receive it.

- The event goes to the selected element, or to the document if nothing is selected, and travels up through its ancestors. Only
  the innermost script listener receives it, and **Send UI Event** returns true. It returns false if no script listened.
- Names are not case-sensitive, and events carry no value: set one with **Set UI Value** first if needed.
- Call it from wherever you handle the button: the Widget Blueprint's **On Key Down**, as in `UMyMenu` above, or an Enhanced Input
  action. Input actions only run in **Game and UI** mode, need **Trigger when Paused** if the game is paused, and should use a
  **Pressed** trigger so that holding the button sends one event.

## The full data flow

```mermaid
flowchart TD
    Player([Player]) --> Slate[Slate]
    Slate -->|mouse, keys, typed text| Widget[Native Web UI widget]
    Slate -->|"navigation, Accept, Back<br/>(navigation config)"| Widget
    Widget --> RmlUi[Document]
    RmlUi -->|click, change, cancel, ...| Scripts[Scripts and React handlers]
    RmlUi -->|click on an element with an id| Clicked[On Element Clicked]
    RmlUi -->|fields with data-value| Values[(Values)]
    Widget -->|"input the document did not use"| Around["On Key Down of the widgets around it,<br/>then the game's input"]
    Around -->|Send UI Event| Widget
    Scripts -->|sendEvent| Queue[Waiting events]
    Queue -->|next tick, value stored first| UIEvent[On UI Event]
    UIEvent --> Game([Your game code])
    Clicked --> Game
    Values -->|Get UI Value| Game
    Game -->|Set UI Value| Values
    Values -->|next tick| RmlUi
```

### From the player to the document

1. **Unreal reads the device** and Slate sends the event to the widget with keyboard focus, or for the mouse, to the widget under
   the cursor.
2. **Keys the document uses** go to it as keys, as in a web page: the arrows, Tab, Enter, Space, Escape and the editing keys. Text
   fields keep the keys they use.
3. **Slate's navigation config** turns the remaining input into Unreal's navigation and actions, as it does for every widget:
   - **Back**, from Escape or the gamepad's back button, sends `cancel` to the selected element before anything else. If a script
     handles it, the button goes no further.
   - **Accept**, from the gamepad's accept button, presses Enter for the selected element, which clicks it.
   - **Navigation**, from the D-pad or the stick, moves the selection in the document. If there is nothing in that direction, the
     widget's **Navigation** rules decide.
4. **The document responds.** RmlUi moves the selection to the nearest element with `nav: auto`, moves a selected slider, or clicks
   an element with `tab-index: auto`. A mouse press and release on the same element clicks it.
5. **What the document did not use bubbles up** to the widgets around it, in **On Key Down**, and then to the game, as with any
   widget.

### Inside the document

6. **The event travels up.** RmlUi sends `click`, `change`, `cancel` or another event to its element and then to each ancestor.
   - **Scripts and React** receive it through `addEventListener` and `on...` handlers. For `cancel` and events sent with
     **Send UI Event**, the first script listener stops it.
   - **The widget's click listener** reports a `click` through **On Element Clicked** straight away, with the id of the clicked
     element or of its nearest ancestor that has one.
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
| Script `sendEvent` | **On UI Event** | The next tick of the widget |
| Field with `data-value` | **Get UI Value** | At once |
| **Set UI Value** | What the document shows | The next tick of the widget |
| **Send UI Event** | Scripts | At once, before the function returns |

## Troubleshooting

| Problem | Look at |
|---|---|
| No keys or gamepad buttons reach the document | The Native Web UI widget, not the Widget Blueprint, must be **In Widget to Focus** |
| The gamepad does nothing until the mouse is used | Nothing is selected. Give the first button `autofocus` |
| The D-pad or arrow keys move focus out of the menu | Set the Native Web UI widget's **Navigation** to **Stop** |
| An element cannot be reached with the gamepad | Give it `tab-index: auto; nav: auto` in the stylesheet. `Base.rcss` gives it to buttons and form fields |
| **On Key Down** does not see a button | The document used it. Only what the document does not use bubbles up |
| Input actions do not run while the menu is open | **UI Only** mode stops them. Use **Game and UI**, and **Trigger when Paused** if the game is paused |
| A script does not react to a key or button | Only the keys and navigation listed in [What the widget does](#what-the-widget-does) reach the document. Send others with **Send UI Event** |
| Escape ends Play in Editor | Escape is the editor's **Stop** key. See [Escape in Play in Editor](#escape-in-play-in-editor) |
| The menu closes when Escape is pressed again | Expected: Escape is **Back**, and the menu's first page goes back by closing. Holding the key that opened it does not close it |
| The mouse cursor appears, but the menu does not | Read the log for `LogNativeWebUI` errors about the document or its script. Check that the Widget Blueprint is added to the viewport above the HUD, with a higher **Z Order** |
| Accept and back are the wrong way round for a platform | They come from Slate's navigation config, which follows the platform. Change it with [your own config](#changing-which-buttons-do-what) |
