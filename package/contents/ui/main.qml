import QtQuick
import org.kde.plasma.plasmoid

WallpaperItem {
    id: root

    RainView {
        anchors.fill: parent
        background: root.configuration.Image || "file:///usr/share/wallpapers/Next/contents/images/5120x2880.png"
        fps: root.configuration.FrameRate
        options: ({
            blur: root.configuration.Blur,
            density: root.configuration.Density / 100,
            speed: root.configuration.Speed / 100,
            mist: root.configuration.Mist,
            angle: root.configuration.LightAngle,
            diffuse: root.configuration.Diffuse / 100,
            highlights: root.configuration.Highlights / 100,
            lightning: root.configuration.Lightning,
            flashStrength: root.configuration.FlashStrength / 100,
            renderWidth: root.configuration.RenderWidth
        })
    }
}
