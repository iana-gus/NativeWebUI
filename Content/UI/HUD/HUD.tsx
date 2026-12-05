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
		<div id="objective" className="panel">
			<div className="label">Objective</div>
			<div>{objective}</div>
		</div>
	);
}

function Bar({ id, label }: { id: string; label: string }) {
	const value = useValue(id, 100);
	const percent = Math.round(Math.min(Math.max(value, 0), 100));
	return (
		<div id={id}>
			<div className="row"><span className="label">{label}</span><span className="value">{percent}</span></div>
			<div className="track"><div className="fill" style={{ width: `${percent}%` }} /></div>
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
				return (
					<div key={slot} className={slot === selectedSlot ? "slot selected" : "slot"}>
						<div className="label">{slot}</div>
						{item && <div className="name">{item.name}</div>}
						{item && <div className="label">x{item.count}</div>}
					</div>
				);
			})}
		</div>
	);
}

function Ammo() {
	const ammo = useValue("ammo", 30);
	const reserveAmmo = useValue("reserveAmmo", 90);
	return (
		<div id="ammo" className="panel">
			<span className="loaded">{ammo}</span> <span className="label">/ {reserveAmmo}</span>
		</div>
	);
}

function HUD() {
	return (
		<>
			<Objective />
			<div id="crosshair" />
			<div id="vitals" className="panel">
				<Bar id="health" label="Health" />
				<Bar id="stamina" label="Stamina" />
			</div>
			<Items />
			<Ammo />
		</>
	);
}

render(<HUD />, "app");
