// SPDX-License-Identifier: MIT

import { render, sendEvent, useValue } from "native-web-ui";
import { useState } from "react";

function Demo() {
	const [count, setCount] = useState(0);
	const health = useValue("health", 100);
	return (
		<>
			<div className="stat accent">
				<span className="value" id="count">{count}</span>
				<span className="label">Clicks, counted by React</span>
			</div>
			<div className="actions">
				<button id="increment" onClick={() => setCount(count + 1)}>Count up</button>
				<button id="reset" className="quiet" onClick={() => setCount(0)}>Reset</button>
				<button id="damage" className="quiet" onClick={() => sendEvent("damage", 10)}>Take damage</button>
			</div>
			{health < 50 && <p id="warning">Low health: {health}</p>}
		</>
	);
}

render(<Demo />, "app");
