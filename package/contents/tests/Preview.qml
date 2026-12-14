import QtQuick
import "../ui" as Wallpaper

Window {
    width: 960
    height: 540
    visible: true
    title: qsTr("Raindrop FX preview")
    color: "#15222c"

    Wallpaper.RainView {
        anchors.fill: parent
        background: "file:///usr/share/wallpapers/Next/contents/images/5120x2880.png"
        fps: 30
    }
}
