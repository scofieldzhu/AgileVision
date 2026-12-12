import QtQuick
import AgvUiKit 1.0

// 01 · 图像视窗：取景器 + 坐标/缩放读数 + 视图工具条。
DockFrame {
    id: dock
    index: "01"
    title: qsTr("Image View")
    sideText: qsTr("Frame ") + studio.frame.frame + " · " + (viewMode === "3d" ? "CAM 03" : "CAM 01")
    sideDotColor: Theme.brand
    property bool fullscreen: false
    signal fullscreenToggled()

    property string viewMode: "2d"
    property real zoom: 1.0
    property bool showCross: true
    property bool showBox: true
    property string coordText: viewMode === "3d" ? "X 326  Y 142  Z 1.42" : "X 326  Y 142"

    Rectangle {
        id: stage
        anchors.top: parent.top
        anchors.topMargin: 10
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: toolsRow.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 8
        color: Theme.viewport
        border.width: 2
        border.color: Theme.strokeStrong
        radius: Theme.rLg
        clip: true

        Item {
            id: zoomLayer
            anchors.fill: parent
            scale: dock.zoom
            transformOrigin: Item.Center

            InspectionCanvas {
                anchors.fill: parent
                viewMode: dock.viewMode
                showCross: dock.showCross && dock.viewMode === "2d"
                showBox: dock.showBox
                crossX: 0.51
                crossY: 0.34
                scoreText: studio.frame.score
                defectsText: studio.frame.defects
                elapsedText: studio.frame.time
                positionText: studio.frame.pos
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.CrossCursor
            onPositionChanged: function(m) {
                var x = Math.round(m.x / Math.max(1, width) * 1280)
                var y = Math.round(m.y / Math.max(1, height) * 960)
                dock.coordText = "X " + x + "  Y " + y + (dock.viewMode === "3d" ? "  Z 1.42" : "")
            }
            onWheel: function(wheel) {
                dock.zoom = Math.max(0.5, Math.min(2.5, dock.zoom + (wheel.angleDelta.y > 0 ? 0.1 : -0.1)))
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 9
            height: 22
            width: coordLabel.implicitWidth + 16
            radius: Theme.rSm
            color: "#DB040A0E"
            border.width: 1
            border.color: Theme.alpha(Theme.brand, 0.24)
            Text {
                id: coordLabel
                anchors.centerIn: parent
                text: dock.coordText
                color: Theme.viewportFg
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 9
            height: 22
            width: zoomLabel.implicitWidth + 16
            radius: Theme.rSm
            color: "#DB040A0E"
            border.width: 1
            border.color: Theme.alpha(Theme.brand, 0.24)
            Text {
                id: zoomLabel
                anchors.centerIn: parent
                text: Math.round(dock.zoom * 100) + "%"
                color: Theme.viewportFg
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }

    Row {
        id: toolsRow
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 10
        height: 30
        spacing: 5

        ChipButton { text: qsTr("Zoom In"); onClicked: dock.zoom = Math.min(2.5, dock.zoom + 0.25) }
        ChipButton { text: qsTr("Zoom Out"); onClicked: dock.zoom = Math.max(0.5, dock.zoom - 0.25) }
        ChipButton { text: qsTr("Fit"); active: dock.zoom === 1.0; onClicked: dock.zoom = 1.0 }
        Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        ChipButton {
            text: qsTr("Crosshair")
            active: dock.showCross
            enabled: dock.viewMode === "2d"
            onClicked: dock.showCross = !dock.showCross
        }
        ChipButton {
            text: qsTr("Detection Box")
            active: dock.showBox
            enabled: dock.viewMode === "2d"
            onClicked: dock.showBox = !dock.showBox
        }
        Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        SegmentedControl {
            anchors.verticalCenter: parent.verticalCenter
            options: ["2D", "3D"]
            currentIndex: dock.viewMode === "3d" ? 1 : 0
            onActivated: function(index) {
                dock.viewMode = index === 1 ? "3d" : "2d"
                dock.coordText = dock.viewMode === "3d" ? "X 326  Y 142  Z 1.42" : "X 326  Y 142"
            }
        }
        Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        ChipButton {
            text: dock.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen")
            onClicked: dock.fullscreenToggled()
        }
    }
}
