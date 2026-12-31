import QtQuick
import AgvUiKit 1.0
import QtQuick.Controls

// 标题栏：品牌 / 主菜单 / 方案面包屑 / 运行控制 / 外观。
Item {
    id: bar
    height: 60
    signal newRequested()
    signal openRequested()
    signal saveRequested()
    signal saveAsRequested()
    signal closeRequested()
    signal exitRequested()
    signal runOnceClicked()
    signal toggleLoopClicked()
    signal themeToggled()
    // bodyMode 属性自带 bodyModeChanged 通知信号，此处不重复声明。
    property string bodyMode: "flow"

    readonly property var fileItems: [
        { label: qsTr("New Project"), shortcut: "Ctrl+N", action: "new" },
        { label: qsTr("Open Project"), shortcut: "Ctrl+O", action: "open" },
        { separator: true },
        { label: qsTr("Save"), shortcut: "Ctrl+S", action: "save" },
        { label: qsTr("Save As"), shortcut: "Ctrl+Shift+S", action: "saveas" },
        { separator: true },
        { label: qsTr("Close"), shortcut: "Ctrl+W", action: "close" },
        { label: qsTr("Exit"), shortcut: "Alt+F4", action: "exit" }
    ]

    function fileAction(action) {
        fileMenu.close()
        if(action === "new")
            bar.newRequested()
        else if(action === "open")
            bar.openRequested()
        else if(action === "save")
            bar.saveRequested()
        else if(action === "saveas")
            bar.saveAsRequested()
        else if(action === "close")
            bar.closeRequested()
        else if(action === "exit")
            bar.exitRequested()
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.bgSubtle }
            GradientStop { position: 0.72; color: Theme.bgPanel }
        }
    }

    // 顶部 4px 信号条
    Rectangle {
        width: parent.width
        height: 4
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Theme.brand }
            GradientStop { position: 0.46; color: Theme.accent }
            GradientStop { position: 0.82; color: "transparent" }
        }
    }
    Rectangle {
        width: parent.width * 0.55
        height: 8
        y: 1
        opacity: 0.18
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Theme.brand }
            GradientStop { position: 1; color: "transparent" }
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 2
        color: Theme.strokeBase
    }

    Row {
        id: brandRow
        x: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 9
        BrandMark {
            width: 25
            height: 25
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "AGV Studio"
            color: Theme.fgStrong
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.fsLg
            font.weight: Font.Bold
            font.letterSpacing: -0.1
        }
    }

    Row {
        id: menuRow
        x: 18 + brandRow.implicitWidth + 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Item {
            id: fileTrigger
            width: 44
            height: 32
            Rectangle {
                anchors.fill: parent
                radius: Theme.rSm
                color: (fileMouse.containsMouse || fileMenu.opened) ? Theme.bgHover : "transparent"
            }
            Text {
                anchors.centerIn: parent
                text: qsTr("File")
                color: (fileMouse.containsMouse || fileMenu.opened) ? Theme.fgStrong : Theme.fgMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
            }
            MouseArea {
                id: fileMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: fileMenu.opened ? fileMenu.close() : fileMenu.open()
            }

            Popup {
                id: fileMenu
                parent: fileTrigger
                x: -6
                y: 38
                width: 232
                padding: 6
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                background: Rectangle {
                    color: Theme.bgPanel
                    border.width: 2
                    border.color: Theme.strokeBase
                    radius: Theme.rLg
                }
                contentItem: Column {
                    spacing: 0
                    Repeater {
                        model: bar.fileItems
                        Rectangle {
                            width: fileMenu.availableWidth
                            height: modelData.separator === true ? 9 : 34
                            color: "transparent"
                            Rectangle {
                                visible: modelData.separator === true
                                y: 4
                                width: parent.width
                                height: 1
                                color: Theme.strokeBase
                            }
                            Rectangle {
                                visible: modelData.separator !== true
                                anchors.fill: parent
                                radius: Theme.rMd
                                color: itemMouse.containsMouse ? Theme.bgSelected : "transparent"
                            }
                            Text {
                                visible: modelData.separator !== true
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.label !== undefined ? modelData.label : ""
                                color: itemMouse.containsMouse ? Theme.fgStrong : Theme.fgBase
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fsSm
                                font.weight: Font.Medium
                            }
                            Text {
                                visible: modelData.separator !== true
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.shortcut !== undefined ? modelData.shortcut : ""
                                color: Theme.fgFaint
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fs2xs
                            }
                            MouseArea {
                                id: itemMouse
                                anchors.fill: parent
                                enabled: modelData.separator !== true
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: bar.fileAction(modelData.action)
                            }
                        }
                    }
                }
            }
        }

        Repeater {
            model: [qsTr("Edit"), qsTr("View"), qsTr("Tools"), qsTr("Help")]
            Item {
                width: 44
                height: 32
                Rectangle {
                    anchors.fill: parent
                    radius: Theme.rSm
                    color: menuMouse.containsMouse ? Theme.bgHover : "transparent"
                }
                Text {
                    anchors.centerIn: parent
                    text: modelData
                    color: menuMouse.containsMouse ? Theme.fgStrong : Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSm
                }
                MouseArea {
                    id: menuMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                }
            }
        }
    }

    // Body 工作区模式切换：流程编辑 ↔ 界面编辑（二者互斥）。
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            width: 252
            height: 36
            radius: 8
            color: Theme.bgInput
            border.width: 2
            border.color: Theme.strokeBase
            Row {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 3
                Text {
                    width: 42
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignHCenter
                    text: "BODY"
                    color: Theme.fgFaint
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fs2xs
                    font.letterSpacing: 0.6
                }
                Item {
                    width: 98
                    height: 28
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.rMd
                        color: bar.bodyMode === "flow" ? Theme.brand : "transparent"
                    }
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Flow Edit")
                        color: bar.bodyMode === "flow" ? Theme.fgOnPrimary : Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsSm
                        font.weight: bar.bodyMode === "flow" ? Font.DemiBold : Font.Medium
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: bar.bodyMode = "flow"
                    }
                }
                Item {
                    width: 98
                    height: 28
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.rMd
                        color: bar.bodyMode === "ui" ? Theme.brand : "transparent"
                    }
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("UI Edit")
                        color: bar.bodyMode === "ui" ? Theme.fgOnPrimary : Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsSm
                        font.weight: bar.bodyMode === "ui" ? Font.DemiBold : Font.Medium
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: bar.bodyMode = "ui"
                    }
                }
            }
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        // 显式高度 = 循环按钮的脉冲光环容器高度，所有子项按同一中线对齐。
        height: 38
        spacing: 7

        // 单次执行：一次提交一帧，执行态切换为中止入口。
        AppButton {
            id: singleButton
            anchors.verticalCenter: parent.verticalCenter
            text: studio.runMode === "Single" ? qsTr("Abort Single") : qsTr("Single Run")
            iconName: studio.runMode === "Single" ? "stop" : "play"
            variant: studio.runMode === "Single" ? "danger" : "primary"
            onClicked: {
                if(studio.runMode === "Single")
                    studio.stopRun()
                else
                    bar.runOnceClicked()
            }
        }

        // 循环执行：循环态带脉冲光环，再点变为停止循环。
        Item {
            width: loopButton.width
            height: 38
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                anchors.fill: loopButton
                anchors.margins: -3
                radius: 8
                color: "transparent"
                border.width: 1
                border.color: Theme.accent
                opacity: 0
                SequentialAnimation on opacity {
                    running: studio.runMode === "Looping"
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.42; to: 0.06; duration: 850; easing.type: Easing.InOutQuad }
                    NumberAnimation { from: 0.06; to: 0.42; duration: 850; easing.type: Easing.InOutQuad }
                }
            }
            AppButton {
                id: loopButton
                anchors.centerIn: parent
                text: studio.runMode === "Looping" ? qsTr("Stop Loop") : qsTr("Loop Run")
                iconName: studio.runMode === "Looping" ? "stop" : "loop"
                variant: "accent"
                onClicked: bar.toggleLoopClicked()
            }
        }
        Rectangle { width: 2; height: 22; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        AppButton {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Save")
            iconName: "save"
            onClicked: bar.saveRequested()
        }
        Rectangle { width: 2; height: 22; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        // 语言切换：默认中文，可即时切换至英文源文，便于多语言界面验证。
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 62
            height: 28
            radius: Theme.rMd
            color: Theme.bgInput
            border.width: 2
            border.color: Theme.strokeBase
            Text {
                x: 6
                width: 24
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                text: "中"
                color: studio.uiLanguage === "zh_CN" ? Theme.brand : Theme.fgMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsXs
                font.weight: studio.uiLanguage === "zh_CN" ? Font.DemiBold : Font.Medium
            }
            Text {
                x: 32
                width: 24
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                text: "EN"
                color: studio.uiLanguage === "zh_CN" ? Theme.fgMuted : Theme.brand
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
                font.weight: studio.uiLanguage === "zh_CN" ? Font.Medium : Font.DemiBold
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: studio.toggleUiLanguage()
            }
        }
        Rectangle { width: 2; height: 22; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Appearance")
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        AppButton {
            anchors.verticalCenter: parent.verticalCenter
            iconOnly: true
            iconName: Theme.dark ? "sun" : "moon"
            variant: "ghost"
            onClicked: bar.themeToggled()
        }
    }
}
