import QtQuick
import AgvUiKit 1.0

// 工具属性 · 图像页：图像类工具的内嵌取景器、缩放与显示选项。
Item {
    id: root
    property bool fullscreen: false
    property string viewMode: "2d"
    property bool showCross: true
    property bool showBox: true
    property real zoom: 1
    property int hoverX: 326
    property int hoverY: 142
    signal fullscreenRequested()
    signal exitFullscreenRequested()

    readonly property string toolType: studio.selectedTool.valid ? studio.selectedTool.type : ""
    readonly property bool is3d: viewMode === "3d"
    readonly property string imageLabel: {
        switch(toolType){
        case "capture": return qsTr("Live Capture")
        case "locate": return qsTr("Template Match Result")
        case "measure": return qsTr("Dimension Measurement Overlay")
        case "defect": return qsTr("Defect Detection Image")
        case "ocr": return qsTr("Character Recognition Image")
        }
        return qsTr("Image")
    }
    readonly property string sourceText: toolType === "capture" ? "CAM 01 · 1280×960" :
        qsTr("Upstream · ") + (studio.selectedTool.valid ? studio.selectedTool.sub : "")
    readonly property string optionsText: is3d ? qsTr("Height Coloring") :
        (showCross && showBox ? qsTr("Crosshair + Detection Box") : (showCross ? qsTr("Crosshair") : (showBox ? qsTr("Detection Box") : qsTr("None"))))
    readonly property real stageWidth: root.fullscreen ? width - 48 : width - 24
    readonly property real stageHeight: root.fullscreen ? Math.max(220, height - 300) : stageWidth * 42 / 64

    function notify(text) {
        studio.notify(text)
    }

    onVisibleChanged: {
        if(!visible && fullscreen)
            exitFullscreenRequested()
    }
    Connections {
        target: studio
        function onSelectedChanged() {
            if(root.fullscreen)
                root.exitFullscreenRequested()
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: root.fullscreen
        radius: 14
        color: Theme.bgPanel
        z: -1
    }

    Rectangle {
        id: stage
        x: root.fullscreen ? 24 : 12
        y: 12
        width: root.stageWidth
        height: root.stageHeight
        color: Theme.viewport
        border.width: 2
        border.color: Theme.strokeStrong
        radius: Theme.rLg
        clip: true

        Item {
            anchors.fill: parent
            scale: root.zoom
            transformOrigin: Item.Center

            InspectionCanvas {
                anchors.fill: parent
                viewMode: root.viewMode
                showCross: root.showCross && !root.is3d
                showBox: root.showBox && !root.is3d
                crossX: 0.51
                crossY: 0.34
                scoreText: studio.frame.score
                defectsText: studio.frame.defects
                elapsedText: studio.frame.time
                positionText: root.hoverX + ", " + root.hoverY
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.CrossCursor
            onPositionChanged: function(m) {
                root.hoverX = Math.round(m.x / Math.max(1, width) * 1280)
                root.hoverY = Math.round(m.y / Math.max(1, height) * 960)
            }
            onWheel: function(wheel) {
                root.zoom = Math.max(0.5, Math.min(2.5, root.zoom + (wheel.angleDelta.y > 0 ? 0.1 : -0.1)))
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 9
            height: 22
            width: coordText.implicitWidth + 16
            radius: Theme.rSm
            color: "#DB040A0E"
            border.width: 1
            border.color: Theme.alpha(Theme.brand, 0.24)
            Text {
                id: coordText
                anchors.centerIn: parent
                text: "X " + root.hoverX + "  Y " + root.hoverY + (root.is3d ? "  Z 1.42" : "")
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
            width: zoomText.implicitWidth + 16
            radius: Theme.rSm
            color: "#DB040A0E"
            border.width: 1
            border.color: Theme.alpha(Theme.brand, 0.24)
            Text {
                id: zoomText
                anchors.centerIn: parent
                text: Math.round(root.zoom * 100) + "%"
                color: Theme.viewportFg
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }

    Flow {
        id: tools
        x: stage.x
        y: stage.y + stage.height + 10
        width: stage.width
        height: childrenRect.height
        spacing: 5

        ChipButton {
            text: qsTr("Zoom In")
            bordered: true
            onClicked: root.zoom = Math.min(2.5, root.zoom + 0.25)
        }
        ChipButton {
            text: qsTr("Zoom Out")
            bordered: true
            onClicked: root.zoom = Math.max(0.5, root.zoom - 0.25)
        }
        ChipButton {
            text: qsTr("Fit")
            bordered: true
            active: root.zoom === 1
            onClicked: root.zoom = 1
        }
        Item {
            width: 2
            height: 28
            Rectangle {
                width: 2
                height: 16
                anchors.centerIn: parent
                color: Theme.strokeBase
            }
        }
        ChipButton {
            text: qsTr("Crosshair")
            bordered: true
            active: root.showCross
            enabled: !root.is3d
            onClicked: {
                root.showCross = !root.showCross
                root.notify(root.showCross ? qsTr("Crosshair shown") : qsTr("Crosshair hidden"))
            }
        }
        ChipButton {
            text: qsTr("Detection Box")
            bordered: true
            active: root.showBox
            enabled: !root.is3d
            onClicked: {
                root.showBox = !root.showBox
                root.notify(root.showBox ? qsTr("Detection Box shown") : qsTr("Detection Box hidden"))
            }
        }
        Item {
            width: 2
            height: 28
            Rectangle {
                width: 2
                height: 16
                anchors.centerIn: parent
                color: Theme.strokeBase
            }
        }
        Rectangle {
            width: 74
            height: 28
            radius: Theme.rSm
            color: Theme.bgSubtle
            border.width: 2
            border.color: Theme.strokeBase

            Row {
                anchors.fill: parent
                Rectangle {
                    width: parent.width / 2
                    height: parent.height
                    radius: Theme.rSm
                    color: !root.is3d ? Theme.bgSelected : "transparent"
                    Text {
                        anchors.centerIn: parent
                        text: "2D"
                        color: !root.is3d ? Theme.brandInk : Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.Bold
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.viewMode = "2d"
                            root.notify(qsTr("Switched to 2D grayscale view"))
                        }
                    }
                }
                Rectangle {
                    width: parent.width / 2
                    height: parent.height
                    radius: Theme.rSm
                    color: root.is3d ? Theme.bgSelected : "transparent"
                    Text {
                        anchors.centerIn: parent
                        text: "3D"
                        color: root.is3d ? Theme.brandInk : Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.Bold
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.viewMode = "3d"
                            root.notify(qsTr("Switched to 3D height view"))
                        }
                    }
                }
            }
        }
        Item {
            width: 2
            height: 28
            Rectangle {
                width: 2
                height: 16
                anchors.centerIn: parent
                color: Theme.strokeBase
            }
        }
        ChipButton {
            text: root.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen")
            bordered: true
            active: root.fullscreen
            onClicked: root.fullscreenRequested()
        }
    }

    Text {
        x: stage.x
        y: tools.y + tools.height + 8
        width: stage.width
        horizontalAlignment: Text.AlignHCenter
        text: qsTr(root.imageLabel) + " · " + (studio.selectedTool.valid ? qsTr(studio.selectedTool.name) : "") +
              "（" + (studio.selectedTool.valid ? qsTr(studio.selectedTool.sub) : "") + "）"
        color: Theme.fgFaint
        font.family: Theme.fontMono
        font.pixelSize: Theme.fs2xs
        elide: Text.ElideRight
    }

    Column {
        x: stage.x
        y: tools.y + tools.height + 30
        width: stage.width
        spacing: 0

        Rectangle {
            width: parent.width
            height: 2
            color: Theme.strokeSubtle
        }
        Repeater {
            model: [
                { label: qsTr("Image Source"), value: root.sourceText },
                { label: qsTr("Current Frame"), value: "#" + studio.frame.frame },
                { label: qsTr("View Mode"), value: root.is3d ? qsTr("3D Height") : qsTr("2D Grayscale") },
                { label: qsTr("Display Options"), value: root.optionsText }
            ]
            Item {
                width: parent.width
                height: 28
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.value
                    color: Theme.fgStrong
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    width: parent.width - 100
                    horizontalAlignment: Text.AlignRight
                }
            }
        }
    }
}
