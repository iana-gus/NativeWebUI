// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "Input/CommonAnalogCursor.h"

/** Decides where the gamepad's accept button goes, for TNativeWebUIAnalogCursor. */
class NATIVEWEBUICOMMONUI_API FNativeWebUIAcceptRoute
{
public:
	/** True if a Native Web UI page has the user's focus. */
	static bool HasFocusedPage(uint32 UserIndex);

	/**
	 * True if the button goes to the focused page as a key. A repeat and a release go where their press went, even if the press
	 * moved the focus.
	 */
	bool GoesToPage(const FKeyEvent& KeyEvent, EInputEvent InputEvent);

private:
	TOptional<bool> bPressWentToPage;
};

/**
 * CommonUI's analog cursor, except that the gamepad's accept button goes to a focused Native Web UI page as a key, which clicks the
 * page's selected element. CommonUI's cursor makes the button a mouse click at the middle of the focused widget, and the middle of a
 * page is rarely its selected element. Other widgets get CommonUI's click as before.
 *
 * UNativeWebUIActionRouter makes this cursor. A game with its own action router makes it in the router's MakeAnalogCursor:
 *
 *     return FCommonAnalogCursor::CreateAnalogCursor<TNativeWebUIAnalogCursor<>>(*this);
 *
 * A game with its own cursor class names it: TNativeWebUIAnalogCursor<FMyAnalogCursor>.
 */
template <typename BaseCursor = FCommonAnalogCursor>
class TNativeWebUIAnalogCursor : public BaseCursor
{
public:
	TNativeWebUIAnalogCursor(const UCommonUIActionRouterBase& InActionRouter)
		: BaseCursor(InActionRouter)
	{
	}

	virtual bool ShouldVirtualAcceptSimulateMouseButton(const FKeyEvent& InKeyEvent, EInputEvent InputEvent) const override
	{
		return !AcceptRoute.GoesToPage(InKeyEvent, InputEvent) && BaseCursor::ShouldVirtualAcceptSimulateMouseButton(InKeyEvent, InputEvent);
	}

private:
	mutable FNativeWebUIAcceptRoute AcceptRoute;
};
