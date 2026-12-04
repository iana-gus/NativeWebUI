import { render, useValue } from "native-web-ui";

interface Item {
	name: string;
	count: number;
}

const slots = [1, 2, 3, 4, 5];

function Bar({ id, label, value }: { id: string; label: string; value: number }) {
	const percent = Math.round(Math.min(Math.max(value, 0), 100));
	return (
		<div id={id}>
			<div className="row"><span className="label">{label}</span><span className="value">{percent}</span></div>
			<div className="track"><div className="fill" style={{ width: `${percent}%` }} /></div>
		</div>
	);
}

// The game changes these with Set UI Value. The second argument is shown until it does.
function HUD() {
	const health = useValue("health", 100);
	const stamina = useValue("stamina", 100);
	const objective = useValue("objective", "Explore the area");
	const ammo = useValue("ammo", 30);
	const reserveAmmo = useValue("reserveAmmo", 90);
	const items = useValue<Item[]>("items", [{ name: "Medkit", count: 2 }, { name: "Grenade", count: 3 }]);
	const selectedSlot = useValue("selectedSlot", 1);
	return (
		<>
			<div id="objective" className="panel">
				<div className="label">Objective</div>
				<div>{objective}</div>
			</div>
			<div id="crosshair" />
			<div id="vitals" className="panel">
				<Bar id="health" label="Health" value={health} />
				<Bar id="stamina" label="Stamina" value={stamina} />
			</div>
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
			<div id="ammo" className="panel">
				<span className="loaded">{ammo}</span> <span className="label">/ {reserveAmmo}</span>
			</div>
		</>
	);
}

render(<HUD />, "app");
