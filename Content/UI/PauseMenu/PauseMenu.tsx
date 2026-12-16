// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

import { render, sendEvent, useValue } from "native-web-ui";
import { useState } from "react";

function Main({ openSettings }: { openSettings: () => void }) {
	return (
		<>
			<div className="kicker"><div className="diamond" /><span>{NSLOCTEXT("PauseMenu", "Chapter", "Chapter II  ·  The Tower")}</span></div>
			<h1>{NSLOCTEXT("PauseMenu", "Paused", "Paused")}</h1>
			<div className="rule" />
			<button id="resume" autoFocus onClick={() => sendEvent("resume")}>{NSLOCTEXT("PauseMenu", "Resume", "Resume")}</button>
			<button id="settings" onClick={openSettings}>{NSLOCTEXT("PauseMenu", "Settings", "Settings")}</button>
			<button id="quit" onClick={() => sendEvent("quit")}>{NSLOCTEXT("PauseMenu", "Quit", "Quit")}</button>
		</>
	);
}

// Sending an event stores its value under the same name, so useValue then returns it.
function Settings({ close }: { close: () => void }) {
	const volume = useValue("volume", 100);
	const subtitles = useValue("subtitles", true);
	const playerName = useValue("playerName", "");
	return (
		<>
			<div className="kicker"><div className="diamond" /><span>{NSLOCTEXT("PauseMenu", "Options", "Options")}</span></div>
			<h1>{NSLOCTEXT("PauseMenu", "Settings", "Settings")}</h1>
			<div className="rule" />
			<div className="setting">
				<span className="setting-label">{NSLOCTEXT("PauseMenu", "Volume", "Volume")}</span>
				<input id="volume" type="range" min={0} max={100} step={5} value={volume} autoFocus
					onChange={event => sendEvent("volume", Number(event.target.value))} />
				<span className="setting-value">{volume}</span>
			</div>
			<div className="setting">
				<span className="setting-label">{NSLOCTEXT("PauseMenu", "Subtitles", "Subtitles")}</span>
				<input id="subtitles" type="checkbox" checked={subtitles} onChange={event => sendEvent("subtitles", event.target.checked)} />
				<span className="setting-value">{subtitles ? NSLOCTEXT("PauseMenu", "On", "On") : NSLOCTEXT("PauseMenu", "Off", "Off")}</span>
			</div>
			<div className="setting">
				<span className="setting-label">{NSLOCTEXT("PauseMenu", "PlayerName", "Player name")}</span>
				<input id="playerName" type="text" maxLength={20} value={playerName} onChange={event => sendEvent("playerName", event.target.value)} />
			</div>
			<button id="back" onClick={close}>{NSLOCTEXT("PauseMenu", "Back", "Back")}</button>
		</>
	);
}

function PauseMenu() {
	const [isInSettings, setIsInSettings] = useState(false);
	const close = () => setIsInSettings(false);
	return (
		// Content/UI/DA_UIInput sends "togglePause" for the gamepad's menu button, which closes the menu from any page.
		<div id="menu" onCancel={() => isInSettings ? close() : sendEvent("resume")} onTogglePause={() => sendEvent("resume")}>
			<div id="panel">
				{isInSettings ? <Settings close={close} /> : <Main openSettings={() => setIsInSettings(true)} />}
				<div id="prompts">
					<span className="key">Enter</span><span className="prompt">{NSLOCTEXT("PauseMenu", "Select", "Select")}</span>
					<span className="key">Esc</span><span className="prompt">{NSLOCTEXT("PauseMenu", "Back", "Back")}</span>
				</div>
			</div>
		</div>
	);
}

render(<PauseMenu />, "app");
