import QtQuick
import QtQuick.Window

// Draws a GameView's frame through a shader (scanlines or CRT) instead of the
// view drawing it plainly. filter: 0 off, 1 scanlines, 2 CRT.
ShaderEffect {
    id: effect

    required property GameView view
    property int filter: 0

    readonly property var source: view
    readonly property size sourceSize: view.frameSize
    readonly property size outputSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)

    visible: filter > 0 && view.frameSize.width > 0
    x: view.contentRect.x
    y: view.contentRect.y
    width: view.contentRect.width
    height: view.contentRect.height
    fragmentShader: filter === 2 ? "qrc:/gametime/shaders/crt.frag.qsb" : "qrc:/gametime/shaders/scanlines.frag.qsb"
}
