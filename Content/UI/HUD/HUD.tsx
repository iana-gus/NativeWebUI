// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

import { render, useValue } from "native-web-ui";

interface Item {
	name: string;
	count: number;
}

const slots = [1, 2, 3, 4, 5];

// The game changes these values with Set UI Value. The second argument of useValue is shown until it does. Each part reads only the
// values it shows, so a change renders only that part again.

function Objective() {
	const objective = useValue("objective", "Explore the area");
	return (
		<div id="objective">
			<div className="tag"><div className="diamond" /><span>{NSLOCTEXT("HUD", "Objective", "Objective")}</span></div>
			<div className="objective-text">{objective}</div>
			<div className="rule" />
		</div>
	);
}

const compassLabels: Record<number, string> = { 0: "N", 45: "NE", 90: "E", 135: "SE", 180: "S", 225: "SW", 270: "W", 315: "NW" };
const compassWidth = 480;
const pixelsPerDegree = 2.6;

/** Where a bearing appears on the compass, or null when it is out of view. */
function compassPosition(bearing: number, heading: number) {
	const offset = ((bearing - heading + 540) % 360) - 180;
	return Math.abs(offset) * pixelsPerDegree > compassWidth / 2 ? null : compassWidth / 2 + offset * pixelsPerDegree;
}

/** A distance in metres, as a player reads it. */
function formatDistance(metres: number) {
	return metres < 1000 ? `${Math.round(metres)} m` : `${(metres / 1000).toFixed(1)} km`;
}

/**
 * The objective's marker and distance. Out of the compass's view, it waits dimmed at the nearer end, to show which way to turn.
 */
function ObjectiveMarker({ heading }: { heading: number }) {
	const bearing = useValue("objectiveBearing", 65);
	const distance = useValue("objectiveDistance", 120);
	const offset = ((bearing - heading + 540) % 360) - 180;
	const limit = (compassWidth / 2 - 30) / pixelsPerDegree;
	const x = compassWidth / 2 + Math.max(-limit, Math.min(limit, offset)) * pixelsPerDegree;
	return (
		<div id="objective-marker" className={Math.abs(offset) > limit ? "off" : ""} style={{ left: `${x - 30}dp` }}>
			<div className="target" />
			<div className="distance">{formatDistance(distance)}</div>
		</div>
	);
}

// The game sends the camera's heading and the objective's bearing, both clockwise from north in degrees, and its distance in metres.
function Compass() {
	const heading = useValue("heading", 20);
	const marks = [];
	for (let bearing = 0; bearing < 360; bearing += 15) {
		const x = compassPosition(bearing, heading);
		if (x !== null) {
			const label = compassLabels[bearing];
			marks.push(label
				? <div key={bearing} className={bearing % 90 === 0 ? "mark cardinal" : "mark"} style={{ left: `${x - 20}dp` }}>{label}</div>
				: <div key={bearing} className="tick" style={{ left: `${x}dp` }} />);
		}
	}
	return (
		<div id="compass">
			<div className="strip">{marks}</div>
			<div className="needle" />
			<ObjectiveMarker heading={heading} />
		</div>
	);
}

/** A bar that drops at once, with a pale trail that follows, as damage shows in many games. */
function Bar({ id, label, low }: { id: string; label: string; low?: number }) {
	const value = useValue(id, 100);
	const percent = Math.round(Math.min(Math.max(value, 0), 100));
	const isLow = low !== undefined && percent <= low;
	return (
		<div id={id} className={isLow ? "vital low" : "vital"}>
			<div className="vital-head">
				<span className="vital-label">{label}</span>
				<span className="vital-value">{percent}</span>
			</div>
			<div className="bar">
				<div className="trail" style={{ width: `${percent}%` }} />
				<div className="fill" style={{ width: `${percent}%` }} />
				<div className="notches" />
			</div>
		</div>
	);
}

function Items() {
	const items = useValue<Item[]>("items", [{ name: "Medkit", count: 2 }, { name: "Grenade", count: 3 }]);
	const selectedSlot = useValue("selectedSlot", 1);
	return (
		<div id="items">
			{slots.map(slot => {
				const item = items[slot - 1];
				const classes = ["slot"];
				if (slot === selectedSlot) classes.push("selected");
				if (!item) classes.push("empty");
				return (
					<div key={slot} className={classes.join(" ")}>
						<div className="slot-back" />
						<div className="key">{slot}</div>
						{item && <div className="name">{item.name}</div>}
						{item && <div className="count">×{item.count}</div>}
					</div>
				);
			})}
		</div>
	);
}

function Ammo() {
	const weapon = useValue("weapon", "Carbine");
	const ammo = useValue("ammo", 30);
	const magazine = useValue("magazineSize", 30);
	const reserveAmmo = useValue("reserveAmmo", 90);
	const pips = [];
	for (let round = 0; round < magazine; ++round) {
		pips.push(<div key={round} className={round < ammo ? "pip" : "pip spent"} />);
	}
	return (
		<div id="ammo" className={ammo <= magazine / 5 ? "low" : ""}>
			<div className="shade" />
			<div className="weapon">{weapon}</div>
			<div className="counts">
				<span className="loaded">{ammo}</span>
				<span className="divider" />
				<span className="reserve">{reserveAmmo}</span>
			</div>
			<div className="pips">{pips}</div>
		</div>
	);
}

function HUD() {
	return (
		<>
			<Objective />
			<Compass />
			<div id="crosshair">
				<div className="arm up" /><div className="arm down" /><div className="arm left" /><div className="arm right" /><div className="dot" />
			</div>
			<div id="vitals">
				<div className="shade" />
				<Bar id="health" label={NSLOCTEXT("HUD", "Health", "Health")} low={25} />
				<Bar id="stamina" label={NSLOCTEXT("HUD", "Stamina", "Stamina")} />
			</div>
			<Items />
			<Ammo />
		</>
	);
}

render(<HUD />, "app");
