import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.FormLayout {
    id: root

    property var configDialog
    property var wallpaperConfiguration

    property string cfg_Image
    property alias cfg_Blur: blur.value
    property alias cfg_Density: density.value
    property alias cfg_Speed: speed.value
    property alias cfg_Mist: mist.checked
    property alias cfg_LightAngle: angle.value
    property alias cfg_Diffuse: diffuse.value
    property alias cfg_Highlights: highlights.value
    property alias cfg_Lightning: lightning.checked
    property alias cfg_FlashStrength: strength.value
    property alias cfg_FrameRate: fps.value
    property alias cfg_RenderWidth: resolution.value

    RowLayout {
        Kirigami.FormData.label: qsTr("Background image")
        Controls.Button {
            text: root.cfg_Image ? qsTr("Change image…") : qsTr("Choose image…")
            onClicked: picker.open()
        }
        Controls.Button {
            text: qsTr("Use default")
            enabled: !!root.cfg_Image
            onClicked: root.cfg_Image = ""
        }
    }

    FileDialog {
        id: picker
        title: qsTr("Choose a local background image")
        nameFilters: [qsTr("Images (*.jpg *.jpeg *.png *.webp *.avif *.bmp *.jxl)"), qsTr("All files (*)")]
        onAccepted: root.cfg_Image = selectedFile.toString()
    }

    Controls.SpinBox {
        id: blur
        Kirigami.FormData.label: qsTr("Background blur")
        from: 0; to: 6; value: 3
    }
    Controls.SpinBox {
        id: density
        Kirigami.FormData.label: qsTr("Rain density (%)")
        from: 20; to: 200; stepSize: 5; value: 100
    }
    Controls.SpinBox {
        id: speed
        Kirigami.FormData.label: qsTr("Rain speed (%)")
        from: 25; to: 200; stepSize: 5; value: 100
    }
    Controls.CheckBox {
        id: mist
        text: qsTr("Mist on the glass")
        checked: true
    }
    Controls.SpinBox {
        id: angle
        Kirigami.FormData.label: qsTr("Droplet light angle (°)")
        from: 0; to: 360; stepSize: 5; value: 135
    }
    Controls.SpinBox {
        id: diffuse
        Kirigami.FormData.label: qsTr("Diffuse light (%)")
        from: 0; to: 100; stepSize: 5; value: 20
    }
    Controls.SpinBox {
        id: highlights
        Kirigami.FormData.label: qsTr("Drop highlights (%)")
        from: 0; to: 100; stepSize: 5
    }
    Controls.CheckBox {
        id: lightning
        text: qsTr("Storm lightning flashes")
    }
    Controls.SpinBox {
        id: strength
        Kirigami.FormData.label: qsTr("Flash intensity (%)")
        from: 0; to: 50; stepSize: 5; value: 20
        enabled: lightning.checked
    }
    Controls.SpinBox {
        id: fps
        Kirigami.FormData.label: qsTr("Frame rate (FPS)")
        from: 30; to: 60; stepSize: 30; value: 30
    }
    Controls.SpinBox {
        id: resolution
        Kirigami.FormData.label: qsTr("Maximum render width (px)")
        from: 640; to: 2560; stepSize: 160; value: 1920
    }
}
