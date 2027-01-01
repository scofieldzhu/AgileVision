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
    /// @brief 编辑 / 显示 互斥模式：显示态隐藏工具栏与属性栏，画板进入只读预览。
    property bool editMode: true
    property string selectedId: ""
    property string drawType: ""
    property real zoom: 1.0
    property color screenColor: UiEditorStyle.parseColor(studio.uiScreenBg, UiEditorStyle.screenLightBg)
    property var controlList: studio.uiControls
    /// @brief 数据链接选择器状态：目标模式（inspector / dialog）、控件 ID 与纯 UI 数据源树。
    property string linkTargetMode: ""
    property string linkTargetControlId: ""
    property var linkTree: []
    readonly property var selectedControl: {
        for(let i = 0; i < controlList.length; ++i){
            if(controlList[i].id === selectedId)
                return controlList[i]
        }
        return ({})
    }

    signal settingsRequested(string id, var values)
    signal notifyRequested(string text)
    /// @brief 控件设置对话框内的数据链接选择结果（由宿主写回对话框实时值，确认后才落库）。
    signal dialogLinkPicked(string id, string key)

    function applySettings(id, values) {
        let previousLink = ""
        for(let i = 0; i < panel.controlList.length; ++i){
            if(panel.controlList[i].id === id){
                const prop = panel.controlList[i].prop
                previousLink = prop !== undefined && prop.link !== undefined ? String(prop.link) : ""
                break
            }
        }
        // 先写入除链接以外的属性（含格式文本），使数据链接按更新后的格式重新校验。
        for(const key in values){
            if(key === "link")
                continue
            studio.updateUiControlProperty(id, key, values[key])
        }
        if(values.link !== undefined){
            const nextLink = String(values.link)
            if(nextLink.length > 0 && nextLink === previousLink){
                // 链接未变化：格式变化后仍兼容则保留；已被格式校验清除时不重复绑定旧链接。
            }else if(!studio.bindUiControlLink(id, nextLink)){
                return false
            }
        }
        panel.notifyRequested(qsTr("Control settings applied"))
        return true
    }
    function openLinkPicker(mode, id, controlType, formatText, currentKey) {
        panel.linkTargetMode = mode
        panel.linkTargetControlId = id
        panel.linkTree = studio.uiDataLinkTree(controlType, formatText !== undefined ? String(formatText) : "")
        const pickerX = mode === "dialog" ? Math.max(16, (panel.width - 404) / 2) : Math.max(16, panel.width - 420)
        const pickerY = mode === "dialog" ? 120 : UiEditorStyle.headHeight + 64
        linkPicker.openFor(pickerX, pickerY, currentKey !== undefined ? String(currentKey) : "")
    }
    function openLinkPickerForDialog(id, controlType, formatText, currentKey) {
        panel.openLinkPicker("dialog", id, controlType, formatText, currentKey)
    }
    function applyLinkPick(key) {
        if(panel.linkTargetMode === "dialog"){
            panel.dialogLinkPicked(panel.linkTargetControlId, key)
            return
        }
        if(panel.linkTargetControlId.length === 0)
            return
        studio.bindUiControlLink(panel.linkTargetControlId, key)
    }
    function openSettingsForSelection() {
        if(!editMode) return
        if(selectedId.length === 0) return
        const ctrl = selectedControl
        if(ctrl.id === undefined) return
        const props = {}
        const src = ctrl.prop !== undefined ? ctrl.prop : ({})
        for(const key in src)
            props[key] = src[key]
        panel.settingsRequested(selectedId, props)
    }
    onEditModeChanged: {
        if(editMode)
            return
        // 切入显示态：放弃绘制、选中与数据源选择，避免残留编辑态叠加层。
        drawType = ""
        selectedId = ""
        linkPicker.close()
    }

    // ---------- 面板标题栏 42px ----------
    Rectangle {
        id: header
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
        // 编辑 / 显示 互斥显示切换。
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            width: 148
            height: 30
            radius: Theme.rMd
            color: Theme.bgInput
            border.width: 2
            border.color: Theme.strokeBase
            Row {
                anchors.fill: parent
                anchors.margins: 2
                spacing: 2
                Item {
                    width: (parent.width - 2) / 2
                    height: parent.height
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.rMd
                        color: panel.editMode ? Theme.brand : "transparent"
                    }
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Edit")
                        color: panel.editMode ? Theme.fgOnPrimary : Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsXs
                        font.weight: panel.editMode ? Font.DemiBold : Font.Medium
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.editMode = true
                    }
                }
                Item {
                    width: (parent.width - 2) / 2
                    height: parent.height
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.rMd
                        color: panel.editMode ? "transparent" : Theme.brand
                    }
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Display")
                        color: panel.editMode ? Theme.fgMuted : Theme.fgOnPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsXs
                        font.weight: panel.editMode ? Font.Medium : Font.DemiBold
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.editMode = false
                    }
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
        visible: panel.editMode
        enabled: visible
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
        anchors.top: panel.editMode ? toolbar.bottom : header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        UiControlCanvas {
            id: canvas
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            width: parent.width - (panel.editMode ? UiEditorStyle.inspectorWidth : 0)
            editable: panel.editMode
            runtimeValues: studio.uiRuntimeValues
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
            visible: panel.editMode
            enabled: visible
            control: panel.selectedControl
            controls: panel.controlList
            screenColor: panel.screenColor
            onValueChanged: function(id, key, value) {
                if(key === "link"){
                    studio.bindUiControlLink(id, value !== undefined ? String(value) : "")
                    return
                }
                studio.updateUiControlProperty(id, key, value)
            }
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
            onBrowseRequested: function(key) {
                if(key !== "link")
                    return
                const c = panel.selectedControl
                if(c.id === undefined)
                    return
                const props = c.prop !== undefined ? c.prop : ({})
                const current = props.link !== undefined ? String(props.link) : ""
                const formatText = props.format !== undefined ? String(props.format) : ""
                panel.openLinkPicker("inspector", panel.selectedId, String(c.type), formatText, current)
            }
        }

        AgvSourcePicker {
            id: linkPicker
            parent: panel
            tree: panel.linkTree
            pickerTitle: qsTr("Select data source")
            allowClear: true
            onPicked: function(key) { panel.applyLinkPick(key) }
            onCleared: { panel.applyLinkPick("") }
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: panel.active && panel.editMode && panel.drawType.length > 0
        onActivated: panel.drawType = ""
    }
    Shortcut {
        sequence: "Delete"
        enabled: panel.active && panel.editMode && panel.selectedId.length > 0 && !panel.textEditing
        onActivated: {
            studio.deleteUiControl(panel.selectedId)
            panel.selectedId = ""
        }
    }
}
