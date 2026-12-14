// SPDX-License-Identifier: MIT

/// <reference path="native.d.ts" />

import { cloneElement, createContext, isValidElement, useSyncExternalStore, type ReactNode } from "react";
import Reconciler from "react-reconciler";
import { ConcurrentRoot, DefaultEventPriority, DiscreteEventPriority, NoEventPriority } from "react-reconciler/constants";

declare global {
	interface HTMLInputElement {
		value: string;
		checked: boolean;
	}
}

declare module "react" {
	interface DOMAttributes<T> {
		/** Escape or the gamepad's back button. Only the innermost handler is called. */
		onCancel?: ReactEventHandler<T> | undefined;
		/** An event sent by the game with Send UI Event: onNextTab receives "nextTab". Only the innermost handler is called. */
		[handler: `on${Capitalize<string>}`]: ((event: any) => void) | undefined;
	}
	interface SVGAttributes<T> {
		/** An SVG file for <svg> to show, relative to the document. Shapes inside <svg> do not work in React; use a file. */
		src?: string | undefined;
	}
}

type Props = Record<string, any>;

interface Instance {
	element: NativeElement;
	props: Props;
	listening: Set<string>;
}

let updatePriority: number = NoEventPriority;
let eventPriority: number = DefaultEventPriority;
let isSettingAttributes = false;

/** Unused, but React's development build rejects null. */
const hostContext = {};

const isEvent = (name: string) => /^on[A-Z]/.test(name);
const toKebabCase = (name: string) => name.replace(/[A-Z]/g, letter => "-" + letter.toLowerCase());

/** A field's type resets its value, and its limits restrict it. */
const attributeOrder = (name: string) => name === "type" ? 0 : name === "value" ? 2 : 1;

function setAttributes({ element }: Instance, oldProps: Props, newProps: Props) {
	const names = [...new Set([...Object.keys(oldProps), ...Object.keys(newProps)])];
	isSettingAttributes = true;
	try {
		for (const name of names.sort((a, b) => attributeOrder(a) - attributeOrder(b))) {
			const value = newProps[name];
			if (value === oldProps[name] || name === "children" || name === "ref" || name === "autoFocus" || isEvent(name)) {
				continue;
			}
			if (name === "style") {
				const oldStyle: Props = oldProps.style ?? {};
				const newStyle: Props = value ?? {};
				for (const property of new Set([...Object.keys(oldStyle), ...Object.keys(newStyle)])) {
					if (newStyle[property] !== oldStyle[property]) {
						element.setStyle(toKebabCase(property), newStyle[property] == null ? null : String(newStyle[property]));
					}
				}
			} else {
				const isRemoved = value == null || value === false;
				element.setAttribute(name === "className" ? "class" : name.toLowerCase(), isRemoved ? null : value === true ? "" : String(value));
			}
		}
	} finally {
		isSettingAttributes = false;
	}
}

/** Listens once for each kind of event, then calls whichever handler the latest render provided. */
function addListeners(instance: Instance) {
	for (const name of Object.keys(instance.props)) {
		if (isEvent(name) && !instance.listening.has(name)) {
			instance.listening.add(name);
			instance.element.addEventListener(name.slice(2).toLowerCase(), event => {
				// As in a browser, only the player's changes count.
				if (isSettingAttributes) {
					return;
				}
				if (event.type === "change") {
					event.target = { value: String(event.value), checked: event.checked };
				}
				const previous = eventPriority;
				eventPriority = DiscreteEventPriority;
				try {
					instance.props[name]?.(event);
				} finally {
					eventPriority = previous;
				}
			});
		}
	}
}

const reconciler = Reconciler({
	rendererPackageName: "native-web-ui",
	rendererVersion: "0.1.0",
	extraDevToolsConfig: null,
	bindToConsole: (method: string, args: any[]) => () => (console as any)[method]?.(...args),
	isPrimaryRenderer: true,
	supportsMutation: true,
	supportsPersistence: false,
	supportsHydration: false,

	createInstance(type: string, props: Props): Instance {
		const instance = { element: ui.createElement(type), props, listening: new Set<string>() };
		setAttributes(instance, {}, props);
		return instance;
	},
	createTextInstance: (text: string) => ui.createText(text),
	appendInitialChild: (parent: Instance, child: Instance | NativeElement) => insert(parent.element, child),
	finalizeInitialChildren: (_instance: Instance, _type: string, props: Props) => props.autoFocus || Object.keys(props).some(isEvent),
	commitMount(instance: Instance) {
		addListeners(instance);
		if (instance.props.autoFocus) {
			instance.element.focus();
		}
	},
	commitUpdate(instance: Instance, _type: string, oldProps: Props, newProps: Props) {
		setAttributes(instance, oldProps, newProps);
		instance.props = newProps;
		addListeners(instance);
	},
	commitTextUpdate: (text: NativeElement, _old: string, value: string) => text.setText(value),
	shouldSetTextContent: () => false,
	getPublicInstance: (instance: Instance | NativeElement) => toElement(instance),

	appendChild: (parent: Instance, child: Instance | NativeElement) => insert(parent.element, child),
	appendChildToContainer: insert,
	insertBefore: (parent: Instance, child: Instance | NativeElement, next: Instance | NativeElement) => insert(parent.element, child, next),
	insertInContainerBefore: insert,
	removeChild: (_parent: Instance, child: Instance | NativeElement) => toElement(child).remove(),
	removeChildFromContainer: (_parent: NativeElement, child: Instance | NativeElement) => toElement(child).remove(),
	clearContainer() {},
	hideInstance: (instance: Instance) => instance.element.setStyle("display", "none"),
	unhideInstance: (instance: Instance, props: Props) => instance.element.setStyle("display", props.style?.display ?? null),
	hideTextInstance: (text: NativeElement) => text.setText(""),
	unhideTextInstance: (text: NativeElement, value: string) => text.setText(value),

	scheduleTimeout: setTimeout,
	cancelTimeout: clearTimeout,
	noTimeout: -1,
	supportsMicrotasks: true,
	scheduleMicrotask: queueMicrotask,
	setCurrentUpdatePriority: (priority: number) => void (updatePriority = priority),
	getCurrentUpdatePriority: () => updatePriority,
	resolveUpdatePriority: () => updatePriority || eventPriority,

	// React requires the rest, but these features do not apply here.
	getRootHostContext: () => hostContext,
	getChildHostContext: () => hostContext,
	prepareForCommit: () => null,
	resetAfterCommit() {},
	preparePortalMount() {},
	getInstanceFromNode: () => null,
	beforeActiveInstanceBlur() {},
	afterActiveInstanceBlur() {},
	prepareScopeUpdate() {},
	getInstanceFromScope: () => null,
	detachDeletedInstance() {},
	NotPendingTransition: null,
	HostTransitionContext: createContext(null),
	resetFormInstance() {},
	requestPostPaintCallback() {},
	shouldAttemptEagerTransition: () => false,
	trackSchedulerEvent() {},
	resolveEventType: () => null,
	resolveEventTimeStamp: () => -1.1,
	maySuspendCommit: () => false,
	maySuspendCommitOnUpdate: () => false,
	maySuspendCommitInSyncRender: () => false,
	preloadInstance: () => true,
	startSuspendingCommit: () => null,
	suspendInstance() {},
	suspendOnActiveViewTransition() {},
	waitForCommitToBeReady: () => null,
	getSuspendedCommitReason: () => null,
});

function toElement(child: Instance | NativeElement): NativeElement {
	return "element" in child ? child.element : child;
}

function insert(parent: NativeElement, child: Instance | NativeElement, next?: Instance | NativeElement) {
	parent.insertBefore(toElement(child), next ? toElement(next) : null);
}

/** Shows a component inside the document's element with this id. */
export function render(node: ReactNode, id: string) {
	const container = ui.getElementById(id);
	if (!container) {
		throw new Error(`There is no element with the id "${id}"`);
	}
	const logError = (error: unknown) => console.error(error);
	const root = reconciler.createContainer(container, ConcurrentRoot, null, false, null, "", logError, logError, logError, () => {}, null);
	// Render now, so that the first frame is complete.
	const update = (newNode: ReactNode) => {
		reconciler.updateContainerSync(newNode, root, null, null);
		reconciler.flushSyncWork();
	};
	update(node);
	// React skips an element it has already rendered, but not a copy. Components keep their state.
	ui.document.addEventListener("languagechange", () => update(isValidElement(node) ? cloneElement(node) : node));
}

/**
 * Values read since they last changed. React reads a value several times for each render, so reading the game's copy only after it
 * changes saves converting it to JSON each time.
 */
const values = new Map<string, { json: string | null; value: unknown; current: boolean }>();
/** The components to tell when a value changes, by its name. */
const subscribers = new Map<string, Set<() => void>>();
/** One subscribe function for each name, so that React does not subscribe again on every render. */
const subscribeFunctions = new Map<string, (callback: () => void) => () => void>();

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

function getSubscribe(name: string) {
	let subscribe = subscribeFunctions.get(name);
	if (!subscribe) {
		subscribe = (callback: () => void) => {
			let callbacks = subscribers.get(name);
			if (!callbacks) {
				callbacks = new Set();
				subscribers.set(name, callbacks);
			}
			callbacks.add(callback);
			return () => void callbacks.delete(callback);
		};
		subscribeFunctions.set(name, subscribe);
	}
	return subscribe;
}

/** Returns the same object until the value changes, as React requires. */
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
	return (useSyncExternalStore(getSubscribe(name), () => readValue(name)) as T | null) ?? fallback;
}

/** Calls On UI Event in the game, which can read the value with Get UI Value and the event's name. */
export function sendEvent(name: string, value?: unknown) {
	ui.sendEvent(name, JSON.stringify(value === undefined ? [] : [value]));
}
