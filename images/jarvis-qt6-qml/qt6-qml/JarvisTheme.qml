pragma Singleton
import QtQuick

QtObject {
    id: theme

    // Core Obsidian & Cyan-Teal HUD Palette (derived from jarvis-orb.gif)
    readonly property color bgVoid: "#030A0C"
    readonly property color bgPanel: "#CC071417"
    readonly property color bgPanelAlt: "#B3061013"
    readonly property color bgElevated: "#12272B"
    readonly property color bgInput: "#09181B"

    readonly property color primary: "#1EEED7"
    readonly property color primaryBright: "#5BF6E6"
    readonly property color primaryDim: "#157C74"
    readonly property color primaryFaint: "#181EEED7"

    readonly property color accentAmber: "#FBA83C"
    readonly property color accentAmberFaint: "#22FBA83C"
    readonly property color danger: "#EA4350"
    readonly property color dangerFaint: "#26EA4350"
    readonly property color success: "#2FD49E"

    readonly property color textPrimary: "#D3EBE8"
    readonly property color textSecondary: "#8CB5B0"
    readonly property color textMuted: "#567E7B"

    readonly property color borderSubtle: "#481F5B5E"
    readonly property color borderStrong: "#881EEED7"

    // Typography
    readonly property string fontDisplay: "Chakra Petch"
    readonly property string fontMono: "JetBrains Mono"

    // State metadata helper
    function stateMeta(stateKey) {
        switch (stateKey) {
        case "listening":
            return { label: "LISTENING", code: "LS-01", color: "#28F5DF", scale: 1.06, intensity: 0.88 }
        case "processing":
            return { label: "PROCESSING", code: "PR-02", color: "#32D4F5", scale: 0.94, intensity: 0.78 }
        case "responding":
            return { label: "RESPONDING", code: "RS-03", color: "#1EEED7", scale: 1.10, intensity: 1.00 }
        case "executing":
            return { label: "EXECUTING TASK", code: "EX-04", color: "#FBA83C", scale: 1.03, intensity: 0.95 }
        default:
            return { label: "STANDBY", code: "SB-00", color: "#1EEED7", scale: 1.00, intensity: 0.55 }
        }
    }

    function formatTime(seconds) {
        var s = Math.max(0, Math.floor(seconds))
        var m = Math.floor(s / 60)
        var r = s % 60
        return m + ":" + (r < 10 ? "0" + r : r)
    }
}
