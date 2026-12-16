// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"

#include "NativeWebUIEvents.generated.h"

/** Why On Element Focused reports an element: what moved the selection to it, or the mouse. */
UENUM(BlueprintType)
enum class ENativeWebUIFocusCause : uint8
{
	/** The player moved the selection with the keyboard or the gamepad: the arrow keys, Tab, the D-pad or the stick. */
	Navigation,
	/** The mouse moved onto the element, or a click or a touch selected it. */
	Mouse,
	/**
	 * A script selected the element, as with focus() or React's autoFocus once the document has loaded. Also when the document moves
	 * the selection itself, as when the selected element is removed.
	 */
	Script,
	/** The document selected the element as it loaded, with autofocus or a script. */
	Load,
};
