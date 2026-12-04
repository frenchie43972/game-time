pragma Singleton
import QtQuick

// Colors and sizes shared across the UI.
QtObject {
    readonly property color bg: "#0f1117"
    readonly property color surface: "#161922"
    readonly property color surfaceRaised: "#202432"
    readonly property color border: "#2a2f3d"
    readonly property color text: "#e8eaf0"
    readonly property color textMuted: "#8a90a2"
    readonly property color accent: "#ff5c7a"
    readonly property color accentText: "#1a0a0f"

    readonly property int radius: 8
    readonly property int sidebarWidth: 248
    readonly property int compactBreakpoint: 900   // below this, the sidebar becomes a drawer
}
