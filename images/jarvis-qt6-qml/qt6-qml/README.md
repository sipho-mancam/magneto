# J.A.R.V.I.S. — Standalone Qt 6 QML GUI

A standalone Qt 6 Quick (QML) cockpit interface matching the obsidian-and-cyan holographic HUD design.

## Files

- `Main.qml` — Top-level `ApplicationWindow` assembling the telemetry header, transcript column, central orb + waveform + command bar, and four task modules.
- `JarvisTheme.qml` & `qmldir` — Singleton color palette, typography tokens (`Chakra Petch`, `JetBrains Mono`), and state metadata.
- `assets/jarvis-orb.gif` — Central glowing cyan particle orb animation.
- `components/HudPanel.qml` — Glassmorphic HUD panel with hairline cyan borders and corner brackets.
- `components/JarvisOrb.qml` — Reactive `AnimatedImage` orb with rotating telemetry rings, state color shift, and live audio scaling.
- `components/AudioWaveform.qml` — Multi-harmonic 2D `Canvas` waveform reacting to live microphone amplitude (`audioLevel`).
- `components/TranscriptPanel.qml` — Live timestamped transcript log and voice telemetry footer.
- `components/BrowserNewsModule.qml` — News briefing feed with category filters, sync indicator, and executive summary reader.
- `components/EmailModule.qml` — Priority inbox triage with thread preview, flag/archive controls, and quick-reply composer.
- `components/MusicModule.qml` — Focus playlist deck with spinning disc, live `Canvas` equalizer, seek bar, and track list.
- `components/CodeModule.qml` — Multi-file code viewer with Explain, Optimize, Run Checks, and Tests terminal actions.

## Quick Preview (Qt 6)

Run directly with Qt 6's `qml` / `qml6` runtime:

```bash
qml6 qt6-qml/Main.qml
```

## Wiring Your Backend (C++ or PySide6)

`Main.qml` exposes a minimal integration surface so you can attach your own voice/AI backend without editing the UI layout:

- **Signals**:
  - `commandSubmitted(string commandText)` — fired when the user submits a typed or preset command.
  - `micToggled(bool active)` — fired when the user toggles microphone capture.
- **Properties**:
  - `jarvisState` — `"standby"`, `"listening"`, `"processing"`, `"responding"`, or `"executing"`.
  - `liveAudioLevel` — bind your `QAudioSource` / `QAudioInput` RMS level (`0.0` to `1.0`) to drive both the orb and waveform.
  - `activeModuleIndex` — `0` (Browser), `1` (Email), `2` (Music), `3` (Code).
- **Functions**:
  - `appendTranscript(speaker, text)` — append a `"USER"` or `"JARVIS"` message to the live transcript.
  - `setAssistantResponse(text, targetModuleIndex)` — update the center spoken headline, log it, and focus the relevant module.
