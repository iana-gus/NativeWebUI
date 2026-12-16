// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

// The react-2 and react-50 scenes of NativeWebUI.Benchmark: the same rows as the markup-2 and markup-50 scenes, written in React.
// The plugin ships the built Values.js. After changing this file, build it again as docs/performance.md describes.

import { render, useValue } from "native-web-ui";

const rows = Array.from({ length: 50 }, (_, index) => index);

// Each row reads only its own value, as the guide recommends, so a change renders only that row again.
function Row({ index }: { index: number }) {
	const value = useValue(`v${index}`, 0);
	return (
		<div className="row">
			<span className="label">Value {index}</span>
			<span className="number" id={`n${index}`}>{value.toFixed(1)}</span>
			<div className="bar" style={{ width: `${value * 2}dp` }} />
		</div>
	);
}

render(<div>{rows.map(index => <Row key={index} index={index} />)}</div>, "app");
