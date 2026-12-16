// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

/// <reference path="native.d.ts" />

// Components are rendered by Preact, which is smaller and faster than React in an interpreter. Its compatibility layer, loaded
// here, lets components import from "react".
import "preact/compat";
import { cloneElement, isValidElement, options, render as preactRender, type ComponentChild } from "preact";
import { useLayoutEffect, useReducer, useRef } from "preact/hooks";

declare module "preact" {
	interface DOMAttributes<Target extends EventTarget> {
		/** An event sent by the game with Send UI Event: onNextTab receives "nextTab". Only the innermost handler is called. */
		[handler: `on${Capitalize<string>}`]: ((event: any) => void) | undefined;
	}
	interface SVGAttributes<Target extends EventTarget = SVGElement> {
		/** An SVG file for <svg> to show, relative to the document. Shapes inside <svg> do not work in components; use a file. */
		src?: string | undefined;
	}
}

// Effects run straight after a render, before the frame is laid out, rather than after a browser's next frame.
options.requestAnimationFrame = queueMicrotask;

// The compatibility layer copies the properties of every element on every render, to turn React's names into a browser's. That costs
// a quarter of the time of a large render here, and the elements below make those changes themselves. Its other work is for
// components, and is kept.
const reactElement = Symbol.for("react.element");
options.vnode = (vnode: any) => {
	const type = vnode.type;
	const props = vnode.props;
	if (typeof type == "function") {
		if ("ref" in props && type.prototype?.render) {
			vnode.ref = props.ref;
			delete props.ref;
		}
		if (type.defaultProps) {
			const withDefaults = { ...props };
			for (const name in type.defaultProps) {
				if (withDefaults[name] === undefined) {
					withDefaults[name] = type.defaultProps[name];
				}
			}
			vnode.props = withDefaults;
		}
	}
	if (vnode.ref && !("ref" in vnode.props)) {
		Object.defineProperty(vnode.props, "ref", { value: vnode.ref, configurable: true, writable: true });
	}
	vnode.$$typeof = reactElement;
};

const toKebabCase = (name: string) => name.replace(/[A-Z]/g, letter => "-" + letter.toLowerCase());

/** Events whose browser names differ from RmlUi's. */
const nativeEventNames: Record<string, string> = { input: "change", focusin: "focus", focusout: "blur", doubleclick: "dblclick" };

/** True while the component sets attributes, whose events the player did not cause. */
let isSettingAttributes = false;

function setQuietly(action: () => void) {
	const previous = isSettingAttributes;
	isSettingAttributes = true;
	try {
		action();
	} finally {
		isSettingAttributes = previous;
	}
}

/**
 * The part of the browser's DOM that Preact uses, over the document's elements. It keeps its own copy of the tree, so that Preact
 * can walk from one element to the next.
 */
abstract class Node {
	parentNode: Element | null = null;
	nextSibling: Node | null = null;
	previousSibling: Node | null = null;

	constructor(readonly native: NativeElement) {}

	get ownerDocument() {
		return elementFactory;
	}

	/** Takes the node out of the copy of the tree, but not out of the document. */
	unlink() {
		const parent = this.parentNode;
		if (!parent) {
			return;
		}
		if (this.previousSibling) {
			this.previousSibling.nextSibling = this.nextSibling;
		} else {
			parent.firstChild = this.nextSibling;
		}
		if (this.nextSibling) {
			this.nextSibling.previousSibling = this.previousSibling;
		} else {
			parent.lastChild = this.previousSibling;
		}
		this.parentNode = this.nextSibling = this.previousSibling = null;
	}

	remove() {
		this.unlink();
		this.native.remove();
	}
}

class Text extends Node {
	readonly nodeType = 3;

	constructor(private text: string) {
		super(ui.createText(text));
	}

	get data() {
		return this.text;
	}

	set data(value: string) {
		value = String(value);
		if (value !== this.text) {
			this.text = value;
			this.native.setText(value);
		}
	}
}

/** What a ref receives: the document's element, with focus(), setStyle() and the rest. */
class Element extends Node {
	readonly nodeType = 1;
	readonly namespaceURI = "http://www.w3.org/1999/xhtml";
	firstChild: Node | null = null;
	lastChild: Node | null = null;
	/** Set by a style object. Takes camel-case names, as React does. */
	readonly style: Record<string, unknown>;
	private fieldValue: unknown = undefined;
	private isChecked: unknown = undefined;
	private listeners?: Map<string, { type: string; listener: (event: NativeEvent) => void }>;

	constructor(native: NativeElement, readonly localName: string) {
		super(native);
		this.style = new Proxy({}, {
			set: (_target, name, value) => {
				if (name === "cssText") {
					this.setAttribute("style", value === "" ? null : value);
				} else {
					setQuietly(() => native.setStyle(toKebabCase(String(name)), value === "" || value == null ? null : String(value)));
				}
				return true;
			},
		});
	}

	get childNodes() {
		const nodes: Node[] = [];
		for (let node = this.firstChild; node; node = node.nextSibling) {
			nodes.push(node);
		}
		return nodes;
	}

	insertBefore(child: Node, next: Node | null) {
		child.unlink();
		child.parentNode = this;
		child.nextSibling = next;
		child.previousSibling = next ? next.previousSibling : this.lastChild;
		if (child.previousSibling) {
			child.previousSibling.nextSibling = child;
		} else {
			this.firstChild = child;
		}
		if (next) {
			next.previousSibling = child;
		} else {
			this.lastChild = child;
		}
		this.native.insertBefore(child.native, next ? next.native : null);
		return child;
	}

	appendChild(child: Node) {
		return this.insertBefore(child, null);
	}

	/** Null removes the attribute. */
	setAttribute(name: string, value: unknown) {
		const isRemoved = value == null || value === false;
		setQuietly(() => this.native.setAttribute(name === "className" ? "class" : name.toLowerCase(),
			isRemoved ? null : value === true ? "" : String(value)));
	}

	removeAttribute(name: string) {
		this.setAttribute(name, null);
	}

	/** Takes a stylesheet property name, such as "background-color". Null removes the property. */
	setStyle(name: string, value: string | null) {
		setQuietly(() => this.native.setStyle(name, value));
	}

	// Preact compares these with what it set last, as React compares properties.
	get value() {
		return this.fieldValue;
	}

	set value(value: unknown) {
		this.fieldValue = value;
		this.setAttribute("value", value == null ? null : String(value));
	}

	get checked() {
		return this.isChecked;
	}

	set checked(value: unknown) {
		this.isChecked = value;
		this.setAttribute("checked", Boolean(value));
	}

	/** A field's first value, which the player can then change. */
	set defaultValue(value: unknown) {
		if (this.fieldValue === undefined) {
			this.setAttribute("value", value == null ? null : String(value));
		}
	}

	set autoFocus(value: unknown) {
		// After the render has put the element in the document.
		if (value) {
			queueMicrotask(() => this.native.focus());
		}
	}

	focus() {
		this.native.focus();
	}

	/** Names are not case-sensitive. */
	addEventListener(type: string, listener: (event: any) => void, capture?: boolean) {
		type = type.toLowerCase();
		const nativeType = nativeEventNames[type] ?? type;
		this.listeners ??= new Map();
		const isListening = [...this.listeners.values()].some(entry => entry.type === nativeType);
		this.listeners.set(`${type}${capture ? " capture" : ""}`, { type: nativeType, listener });
		if (isListening) {
			return;
		}
		this.native.addEventListener(nativeType, event => {
			// As in a browser, only the player's changes count.
			if (isSettingAttributes) {
				return;
			}
			if (event.type === "change") {
				event.target = event.currentTarget = { value: String(event.value), checked: event.checked };
			}
			for (const entry of [...(this.listeners?.values() ?? [])]) {
				if (entry.type === nativeType) {
					entry.listener.call(this, event);
				}
			}
		});
	}

	removeEventListener(type: string, _listener: unknown, capture?: boolean) {
		this.listeners?.delete(`${type.toLowerCase()}${capture ? " capture" : ""}`);
	}
}

/** Where Preact creates elements: the document that elements belong to. */
const elementFactory = {
	nodeType: 9,
	createElementNS: (_namespace: string, tag: string) => new Element(ui.createElement(tag), tag),
	createElement: (tag: string) => new Element(ui.createElement(tag), tag),
	createTextNode: (text: string) => new Text(text),
};

/** Shows a component inside the document's element with this id. */
export function render(node: ComponentChild, id: string) {
	const native = ui.getElementById(id);
	if (!native) {
		throw new Error(`There is no element with the id "${id}"`);
	}
	const container = new Element(native, "div") as any;
	// Renders now, so that the first frame is complete.
	preactRender(node, container);
	// Preact skips an element it has already rendered, but not a copy. Components keep their state.
	ui.document.addEventListener("languagechange", () => preactRender(isValidElement(node) ? cloneElement(node) : node, container));
}

/**
 * Values read since they last changed. Reading the game's copy only after it changes saves converting it to JSON on every render.
 */
const values = new Map<string, { json: string | null; value: unknown; current: boolean }>();
/** The components to tell when a value changes, by its name. */
const subscribers = new Map<string, Set<() => void>>();

ui.document.addEventListener("valuechange", event => {
	// Without names, any value may have changed.
	const names: string[] = typeof event.names === "string" ? JSON.parse(event.names) : [...new Set([...subscribers.keys(), ...values.keys()])];
	for (const name of names) {
		const entry = values.get(name);
		if (entry) {
			entry.current = false;
		}
	}
	for (const name of names) {
		subscribers.get(name)?.forEach(notify => notify());
	}
});

/** Returns the same object until the value changes, so that a component can tell whether it did. */
function readValue(name: string) {
	let entry = values.get(name);
	if (entry?.current) {
		return entry.value;
	}
	const json = ui.getValue(name);
	if (!entry || entry.json !== json) {
		entry = { json, value: json === null ? null : JSON.parse(json, removeSpacesFromNames)[0], current: true };
		values.set(name, entry);
	}
	entry.current = true;
	return entry.value;
}

/** Blueprint structure members can contain spaces. Markup leaves them out too. */
function removeSpacesFromNames(_key: string, value: any) {
	return value && typeof value === "object" && !Array.isArray(value)
		? Object.fromEntries(Object.entries(value).map(([name, member]) => [name.replaceAll(" ", ""), member]))
		: value;
}

/**
 * Reads a value set by the game, and renders again when it changes. Returns the fallback until the game sets it. Only components
 * that read a value render again when it changes, so read each value in the component that shows it.
 */
export function useValue<T>(name: string, fallback: T): T {
	const [, renderAgain] = useReducer((count: number) => count + 1, 0);
	const value = readValue(name) as T | null;
	const shown = useRef(value);
	shown.current = value;
	useLayoutEffect(() => {
		let callbacks = subscribers.get(name);
		if (!callbacks) {
			callbacks = new Set();
			subscribers.set(name, callbacks);
		}
		const notify = () => {
			if (readValue(name) !== shown.current) {
				renderAgain(0);
			}
		};
		callbacks.add(notify);
		// The value may have changed between the render and now.
		notify();
		return () => void callbacks.delete(notify);
	}, [name]);
	return value ?? fallback;
}

/** Calls On UI Event in the game, which can read the value with Get UI Value and the event's name. */
export function sendEvent(name: string, value?: unknown) {
	ui.sendEvent(name, JSON.stringify(value === undefined ? [] : [value]));
}
