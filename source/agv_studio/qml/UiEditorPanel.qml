import QtQuick
import AgvUiKit 1.0

// 用户界面编辑面板：与 Body（工具箱 / 流程画布 / 属性面板）互斥显示。
// 静态布局、工具栏、画板与检查器全部在本 QML 中声明，C++ 只提供控件模型与持久化。
Rectangle {
    id: panel
    color: Theme.bgPanel
    border.width: 2
    border.color: Theme.strokeBase
    radius: 8
    clip: true

    property bool active: false
    property bool textEditing: false
    property string selectedId: ""
    property string drawType: ""
    property real zoom: 1.0
    property color screenColor: UiEditorStyle.parseColor(studio.uiScreenBg, UiEditorStyle.screenLightBg)
    property var controlList: studio.uiControls
    readonly property var selectedControl: {
        for(let i = 0; i < controlList.length; ++i){
            if(controlList[i].id === selectedId)
                return controlList[i]
        }
        return ({})
    }

    signal exitRequested()
    signal settingsRequested(string id, var values)
    signal notifyRequested(string text)

    function applySettings(id, values) {
        for(const key in values)
            studio.updateUiControlProperty(id, key, values[key])
        panel.notifyRequested(qsTr("Control settings applied"))
    }
    function openSettingsForSelection() {
        if(selectedId.length === 0) return
        const ctrl = selectedControl
        if(ctrl.id === undefined) return
        const props = {}
        const src = ctrl.prop !== undefined ? ctrl.prop : ({})
        for(const key in src)
            props[key] = src[key]
        panel.settingsRequested(selectedId, props)
    }

    // ---------- 面板标题栏 42px ----------
    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: UiEditorStyle.headHeight
        color: Theme.bgSubtle
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
        Row {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Rectangle {
                width: 8
                height: 8
                radius: 2
                color: Theme.brand
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("User Interface Editor")
                color: Theme.fgStrong
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsMd
                font.weight: Font.DemiBold
            }
            Rectangle {
                radius: Theme.rSm
                border.width: 1
                border.color: Theme.strokeBase
                color: "transparent"
                height: 19
                width: 132
                Text {
                    anchors.centerIn: parent
                    text: "RUN SCREEN EDITOR"
                    color: Theme.fgFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.letterSpacing: 0.4
                }
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 7
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Settings → UI Editor  ·  Ctrl+U")
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
            AppButton {
                text: qsTr("Cancel")
                onClicked: panel.exitRequested()
            }
            AppButton {
                text: qsTr("OK")
                variant: "primary"
                onClicked: {
                    panel.notifyRequested(qsTr("User interface layout saved"))
                    panel.exitRequested()
                }
            }
        }
    }

    // ---------- 控件工具栏 50px ----------
    UiEditorToolbar {
        id: toolbar
        anchors.top: parent.top
        anchors.topMargin: UiEditorStyle.headHeight
        width: parent.width
        drawType: panel.drawType
        zoom: panel.zoom
        hasSelection: panel.selectedId.length > 0
        screenColor: panel.screenColor
        onBackgroundClicked: {
            const next = panel.screenColor === UiEditorStyle.screenLightBg
                ? UiEditorStyle.screenDarkBg : UiEditorStyle.screenLightBg
            studio.setUiScreenBg(String(next))
        }
        onAddToolClicked: function(type) {
            panel.drawType = panel.drawType === type ? "" : type
        }
        onBringFrontClicked: studio.bringUiControlToFront(panel.selectedId)
        onSendBackClicked: studio.sendUiControlToBack(panel.selectedId)
        onDeleteClicked: {
            studio.deleteUiControl(panel.selectedId)
            panel.selectedId = ""
        }
        onFitClicked: panel.zoom = 1.0
        onSettingsClicked: panel.openSettingsForSelection()
    }

    // ---------- 主体：编辑区 + 属性检查器 ----------
    Item {
        anchors.top: toolbar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        UiControlCanvas {
            id: canvas
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            width: parent.width - UiEditorStyle.inspectorWidth
            controls: panel.controlList
            selectedId: panel.selectedId
            drawType: panel.drawType
            zoom: panel.zoom
            screenColor: panel.screenColor
            layerCount: panel.controlList.length
            onSelectRequested: function(id) { panel.selectedId = id }
            onSettingsRequested: function(id) {
                panel.selectedId = id
                panel.openSettingsForSelection()
            }
            onDrawFinished: function(type, x, y, w, h) {
                const created = studio.addUiControl(type, x, y, w, h)
                panel.drawType = ""
                panel.selectedId = created
            }
            onMoveFinished: function(id, x, y) {
                const c = findControl(id)
                if(c !== null)
                    studio.updateUiControlGeometry(id, x, y, c.w, c.h)
            }
            onResizeFinished: function(id, x, y, w, h) {
                studio.updateUiControlGeometry(id, x, y, w, h)
            }
            onCancelDrawRequested: panel.drawType = ""

            function findControl(id) {
                for(let i = 0; i < panel.controlList.length; ++i){
                    if(panel.controlList[i].id === id) return panel.controlList[i]
                }
                return null
            }
        }

        UiControlInspector {
            id: inspector
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            control: panel.selectedControl
            controls: panel.controlList
            screenColor: panel.screenColor
            onValueChanged: function(id, key, value) { studio.updateUiControlProperty(id, key, value) }
            onGeometryChanged: function(id, key, value) {
                const c = canvas.findControl(id)
                if(c === null) return
                const nx = key === "x" ? value : c.x
                const ny = key === "y" ? value : c.y
                const nw = key === "w" ? value : c.w
                const nh = key === "h" ? value : c.h
                studio.updateUiControlGeometry(id, nx, ny, nw, nh)
            }
            onSelectRequested: function(id) { panel.selectedId = id }
            onBackgroundClicked: toolbar.backgroundClicked()
            onApplyClicked: panel.notifyRequested(qsTr("User interface layout saved"))
            onResetClicked: {
                studio.resetUiScreen()
                panel.selectedId = ""
            }
            onBrowseRequested: panel.notifyRequested(qsTr("Data link picker is not wired yet"))
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: panel.active && panel.drawType.length > 0
        onActivated: panel.drawType = ""
    }
    Shortcut {
        sequence: "Delete"
        enabled: panel.active && panel.selectedId.length > 0 && !panel.textEditing
        onActivated: {
            studio.deleteUiControl(panel.selectedId)
            panel.selectedId = ""
        }
    }
}
