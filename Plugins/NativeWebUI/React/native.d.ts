// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

// What scripts can use besides the JavaScript language. Implemented in NativeWebUIScript.cpp.

interface NativeElement {
	/** Null removes the attribute. */
	setAttribute(name: string, value: string | null): void;
	/** Takes a stylesheet property name, such as "background-color". Null removes the property. */
	setStyle(name: string, value: string | null): void;
	/** Only for text made with createText. */
	setText(text: string): void;
	/** Adds or moves a child. Null puts it last. */
	insertBefore(child: NativeElement, next: NativeElement | null): void;
	/** A removed element cannot be added again. */
	remove(): void;
	/** Directs keys and gamepad buttons to this element. */
	focus(): void;
	/**
	 * Besides RmlUi's events, there is "cancel", for Escape and the gamepad's back button, and any name the game sends with
	 * Send UI Event. Only the innermost listener receives those. Names are not case-sensitive.
	 */
	addEventListener(type: string, listener: (event: NativeEvent) => void): void;
}

interface NativeEvent {
	type: string;
	[parameter: string]: unknown;
}

declare const ui: {
	getElementById(id: string): NativeElement | null;
	createElement(tag: string): NativeElement;
	createText(text: string): NativeElement;
	/**
	 * The whole document. It receives "languagechange", and "valuechange" when values have changed. That event's "names" is a JSON
	 * array of the changed values' names, or missing when any value may have changed, as when a form field changes part of one.
	 */
	readonly document: NativeElement;
	/** Returns a JSON array that holds only the value, or null if it is not set. */
	getValue(name: string): string | null;
	/** Takes a JSON array that holds only the event's value, or nothing. */
	sendEvent(name: string, json: string): void;
};

/** Returns the text in the player's language. Write all three as plain text in quotes, because Unreal finds them by reading the file. */
declare function NSLOCTEXT(namespace: string, key: string, text: string): string;

/** Writes to Unreal's log. */
declare const console: Record<"log" | "info" | "debug" | "warn" | "error", (...values: unknown[]) => void>;

declare function setTimeout(callback: () => void, milliseconds?: number): number;
declare function setInterval(callback: () => void, milliseconds?: number): number;
declare function clearTimeout(id: number): void;
declare function clearInterval(id: number): void;
declare function queueMicrotask(callback: () => void): void;
