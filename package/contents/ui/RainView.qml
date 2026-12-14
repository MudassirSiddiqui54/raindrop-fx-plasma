import QtQuick
import "Native" as Native

Item {
    id: view

    property url background
    property var options: ({})
    property int fps: 30
    readonly property bool rendering: rain.rendering

    Rectangle {
        anchors.fill: parent
        color: "#15222c"
    }

    Image {
        anchors.fill: parent
        source: view.background
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(1920, 1080)
        asynchronous: true
        visible: !rain.rendering
    }

    Native.RainItem {
        id: rain
        anchors.fill: parent
        background: view.background
        options: view.options
        // The static image remains visible when OpenGL is unavailable.
        visible: view.GraphicsInfo.api === GraphicsInfo.OpenGL
        z: rendering ? 1 : -1
    }

    Timer {
        interval: view.fps === 60 ? 16 : 33
        repeat: true
        running: view.visible && rain.visible
        onTriggered: rain.advance()
    }
}
