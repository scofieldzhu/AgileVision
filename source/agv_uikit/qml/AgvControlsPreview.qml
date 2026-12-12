import QtQuick
import QtQuick.Layouts

// 共享控件预览：用于核对 AgvUiKit 控件在 Studio 与工具面板中的视觉一致性。
Item {
    id: preview
    width: 680
    height: 500

    Rectangle {
        anchors.fill: parent
        color: Theme.bgApp
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            AgvLabel {
                text: "AGV TOOLBOX · SHARED CONTROLS"
                variant: "section"
                Layout.fillWidth: true
            }
            AgvButton {
                text: Theme.dark ? "浅色" : "深色"
                onClicked: Theme.dark = !Theme.dark
            }
        }

        AgvPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: "Image Source"
            sideText: "PREVIEW"

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Folder"
                    AgvTextField {
                        anchors.fill: parent
                        placeholder: "Select image folder"
                    }
                }
                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Format"
                    AgvTextField {
                        anchors.fill: parent
                        mono: true
                        text: "*.png;*.jpg"
                    }
                }
                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Mode"
                    AgvComboBox {
                        anchors.fill: parent
                        options: ["连续采集", "触发采集"]
                        value: options[0]
                    }
                }
                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Enable"
                    AgvSwitch {
                        id: enableSwitch
                        checked: true
                        onToggled: checked = value
                    }
                }
                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Cache"
                    AgvCheckBox {
                        id: cacheCheck
                        checked: true
                        text: "缓存最近图像"
                        onToggled: checked = value
                    }
                }
                AgvFormRow {
                    Layout.fillWidth: true
                    label: "Delay"
                    AgvSlider {
                        anchors.fill: parent
                        value: 120
                        minimum: 0
                        maximum: 500
                        step: 10
                        suffix: " ms"
                        onValueEdited: value = newValue
                    }
                }
                AgvDivider { Layout.fillWidth: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    AgvButton { text: "应用"; variant: "primary" }
                    AgvButton { text: "重置" }
                    AgvButton { text: "停止"; variant: "danger" }
                    AgvSegmented {
                        Layout.leftMargin: 8
                        options: ["2D", "3D"]
                        onActivated: currentIndex = index
                    }
                }
            }
        }

        AgvLabel {
            text: "同一套令牌 / 按钮 / 输入 / 选择 / 开关 / 滑块 / 面板外壳，所有工具共用"
            variant: "hint"
            Layout.fillWidth: true
        }
    }
}
