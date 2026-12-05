import QtQuick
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
    signal runClicked()
    signal stopClicked()
    signal themeToggled()

    readonly property var fileItems: [
        { label: "新建工程", shortcut: "Ctrl+N", action: "new" },
        { label: "打开工程", shortcut: "Ctrl+O", action: "open" },
        { separator: true },
        { label: "保存", shortcut: "Ctrl+S", action: "save" },
        { label: "另存为", shortcut: "Ctrl+Shift+S", action: "saveas" },
        { separator: true },
        { label: "关闭", shortcut: "Ctrl+W", action: "close" },
        { label: "退出", shortcut: "Alt+F4", action: "exit" }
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
                text: "文件"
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
            model: ["编辑", "视图", "工具", "帮助"]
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

    // 方案面包屑
    Row {
        x: menuRow.x + menuRow.implicitWidth + 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "方案"
            color: Theme.fgMuted
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsSm
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "/"
            color: Theme.fgFaint
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsSm
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: studio.projectName
            color: Theme.fgStrong
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsSm
            font.weight: Font.DemiBold
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 8
            height: 8
            radius: 4
            visible: studio.dirty
            color: Theme.warning
            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                radius: 7
                color: "transparent"
                border.width: 1
                border.color: Theme.warning
                opacity: 0.25
            }
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 7

        Item {
            width: runButton.width
            height: 38
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                anchors.fill: runButton
                anchors.margins: -3
                radius: 8
                color: "transparent"
                border.width: 1
                border.color: Theme.danger
                opacity: 0
                SequentialAnimation on opacity {
                    running: studio.running
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.35; to: 0.05; duration: 800; easing.type: Easing.InOutQuad }
                    NumberAnimation { from: 0.05; to: 0.35; duration: 800; easing.type: Easing.InOutQuad }
                }
            }
            AppButton {
                id: runButton
                anchors.centerIn: parent
                text: studio.running ? "暂停" : "运行"
                iconName: studio.running ? "pause" : "play"
                variant: studio.running ? "running" : "primary"
                onClicked: bar.runClicked()
            }
        }

        AppButton {
            text: "停止"
            iconName: "stop"
            onClicked: bar.stopClicked()
        }
        Rectangle { width: 2; height: 22; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        AppButton {
            text: "保存"
            iconName: "save"
            onClicked: bar.saveRequested()
        }
        Rectangle { width: 2; height: 22; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "外观"
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        AppButton {
            iconOnly: true
            iconName: Theme.dark ? "sun" : "moon"
            variant: "ghost"
            onClicked: bar.themeToggled()
        }
    }
}
