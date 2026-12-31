pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// AgvSourcePicker：通用「数据源选择」弹层控件（流程 → 工具 → SourcePin 三级树）。
//
// 只消费纯 UI 树数据，不依赖任何领域对象：树由 agv_uikit/source_pin_tree.h 的
// BuildSourcePinTree(snapshot, filter) 生成（snapshot 由各面板 ViewModel 适配器填充），
// 或调用方自行构造同构节点：
//   { id: 唯一字符串, label: 显示名, kind: "process" | "tool" | "pin",
//     key: "工具名.引脚名"（仅 pin）, type: "BOOL/INT/FLOAT/STRING", value: "当前值",
//     badge: 可选徽标文本, tone: "warning"（可选徽标色调）, children: [子节点] }
//
// 使用方式：
//   AgvSourcePicker {
//       id: picker
//       parent: root                 // 弹层相对哪个面板定位（影响开窗位置与边界夹紧）
//       tree: root.sourceTree
//       pickerTitle: qsTr("Select data source")
//       allowClear: true
//       onPicked: function(key) { ... }
//       onCleared: { ... }
//   }
//   picker.openFor(x, y, currentKey)
//
// 交互：支持搜索（匹配节点名 / 引用 / 类型 / 当前值，命中时自动展开路径）、流程与工具节点点击展开/折叠、
// 叶子 SourcePin 点击回传 key 并关闭；可选 allowClear 提供「清除链接」动作。
Popup {
    id: picker

    // ---- 输入属性 ----
    property var tree: []
    /// @brief 定位基准面板（默认取弹层的 parent），用于开窗坐标夹紧与宽度适配。
    property var bounds: parent
    property string pickerTitle: qsTr("Select data source")
    property string emptyText: qsTr("No upstream output found in this process")
    property bool allowClear: false
    /// @brief 当前绑定的数据源引用，用于高亮选中行。
    property string currentKey: ""
    /// @brief 最近一次打开时的边界夹紧边距。
    property int edgeMargin: 8

    // ---- 输出信号 ----
    signal picked(string key)
    signal cleared()

    // ---- 内部状态 ----
    property string filterText: ""
    property var collapsedIds: ({})
    property var rows: picker.buildRows(picker.tree, picker.collapsedIds, picker.filterText)

    /// @brief 打开弹层：x / y 为相对 parent 的坐标，key 为当前高亮的数据源引用（可省略）。
    function openFor(x, y, key) {
        picker.currentKey = key !== undefined && key !== null ? String(key) : ""
        picker.filterText = ""
        searchField.text = ""
        picker.collapsedIds = ({})
        var parent_width = bounds && bounds.width ? bounds.width : 0
        var parent_height = bounds && bounds.height ? bounds.height : 0
        var panel_height = picker.height > 0 ? picker.height : picker.implicitHeight
        if(panel_height <= 0){
            panel_height = 420
        }
        var max_x = Math.max(edgeMargin, parent_width - picker.width - edgeMargin)
        var max_y = Math.max(edgeMargin, parent_height - panel_height - edgeMargin)
        picker.x = Math.max(edgeMargin, Math.min(x, max_x))
        picker.y = Math.max(edgeMargin, Math.min(y, max_y))
        picker.open()
    }

    /// @brief 展开 / 折叠流程或工具节点。
    function toggleNode(node_id) {
        var next = {}
        for(var key in collapsedIds){
            next[key] = collapsedIds[key]
        }
        if(next[node_id]){
            delete next[node_id]
        }else{
            next[node_id] = true
        }
        picker.collapsedIds = next
    }

    /// @brief 清除当前链接并回传 cleared 信号。
    function clearLink() {
        picker.cleared()
        picker.close()
    }

    // 节点自身是否命中搜索关键字（标签 / 引用 / 类型 / 当前值）。
    function nodeMatchesSelf(node, needle) {
        if(node === null || node === undefined){
            return false
        }
        var fields = [node.label, node.key, node.type, node.value]
        for(var i = 0; i < fields.length; ++i){
            if(fields[i] === undefined || fields[i] === null){
                continue
            }
            if(String(fields[i]).toLowerCase().indexOf(needle) >= 0){
                return true
            }
        }
        return false
    }

    // 节点自身或其任一后代命中搜索关键字。
    function subtreeMatches(node, needle) {
        if(nodeMatchesSelf(node, needle)){
            return true
        }
        var children = node && node.children ? node.children : []
        for(var i = 0; i < children.length; ++i){
            if(subtreeMatches(children[i], needle)){
                return true
            }
        }
        return false
    }

    // 把树按搜索词与折叠状态展平为可渲染行列表。
    function buildRows(treeNodes, collapsed, filter) {
        var rows = []
        var needle = filter !== undefined && filter !== null ? String(filter).trim().toLowerCase() : ""
        var root_nodes = treeNodes || []

        function appendRow(node, depth, ancestor_matched) {
            var children = node.children || []
            var kind = node.kind ? String(node.kind) : "pin"
            var has_children = children.length > 0
            var self_matched = needle.length > 0 && nodeMatchesSelf(node, needle)
            var force_children = needle.length > 0 && (ancestor_matched || self_matched)
            var node_id = node.id ? String(node.id) : ""
            var is_collapsed = needle.length === 0 && !!(collapsed && collapsed[node_id])
            rows.push({
                id: node_id,
                label: node.label ? String(node.label) : "",
                kind: kind,
                key: node.key ? String(node.key) : "",
                type: node.type ? String(node.type) : "",
                value: node.value !== undefined && node.value !== null ? String(node.value) : "",
                badge: node.badge ? String(node.badge) : "",
                tone: node.tone ? String(node.tone) : "",
                depth: depth,
                hasChildren: has_children,
                expanded: has_children && !is_collapsed
            })
            if(!has_children || is_collapsed){
                return
            }
            for(var i = 0; i < children.length; ++i){
                var child = children[i]
                if(needle.length > 0 && !force_children && !subtreeMatches(child, needle)){
                    continue
                }
                appendRow(child, depth + 1, force_children)
            }
        }

        for(var r = 0; r < root_nodes.length; ++r){
            if(needle.length > 0 && !subtreeMatches(root_nodes[r], needle)){
                continue
            }
            appendRow(root_nodes[r], 0, false)
        }
        return rows
    }

    width: bounds && bounds.width > 0 ? Math.min(404, bounds.width - 16) : 404
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: Theme.rMd
        color: Theme.bgPanel
        border.width: 2
        border.color: Theme.brand
    }

    contentItem: Column {
        id: contentColumn
        spacing: 0

        // ---- 标题栏 ----
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            height: 30
            color: Theme.brandTint
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: picker.pickerTitle
                color: Theme.brandInk
                font.family: Theme.fontUi
                font.pixelSize: Theme.fs2xs
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
        }

        // ---- 搜索栏 ----
        Item {
            anchors.left: parent.left
            anchors.right: parent.right
            height: 42

            AgvTextField {
                id: searchField
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                height: 28
                pixelSize: Theme.fs2xs
                placeholder: qsTr("Search tools / pins / types")
                onTextEdited: picker.filterText = text
                onAccepted: {
                    if(picker.rows.length === 1 && picker.rows[0].key.length > 0){
                        picker.currentKey = picker.rows[0].key
                        picker.picked(picker.rows[0].key)
                        picker.close()
                    }
                }
            }
        }

        // ---- 分隔线 ----
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            height: 1
            color: Theme.strokeSubtle
        }

        // ---- 树节点列表 ----
        ListView {
            id: rowList
            visible: picker.rows.length > 0
            anchors.left: parent.left
            anchors.right: parent.right
            height: picker.rows.length > 0 ? Math.min(picker.rows.length * rowHeight, maxListHeight) : 0
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: picker.rows
            readonly property int rowHeight: 28
            readonly property int maxListHeight: 360
            ScrollBar.vertical: AgvScrollBar { }

            delegate: Item {
                id: rowItem
                required property var modelData
                required property int index
                readonly property bool isPin: modelData.kind === "pin"
                readonly property bool isSelected: isPin && picker.currentKey === modelData.key
                width: rowList.width
                height: rowList.rowHeight

                Rectangle {
                    anchors.fill: parent
                    color: rowItem.isSelected ? Theme.bgSelected
                        : (rowMouse.containsMouse ? Theme.bgHover : "transparent")
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8 + rowItem.modelData.depth * 14
                    anchors.rightMargin: 8
                    spacing: 5

                    Item {
                        Layout.preferredWidth: 10
                        Layout.preferredHeight: 10
                        AgvIcon {
                            anchors.centerIn: parent
                            visible: rowItem.modelData.hasChildren
                            width: 9
                            height: 9
                            name: "chevron-right"
                            rotation: rowItem.modelData.expanded ? 90 : 0
                            color: Theme.fgMuted
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            visible: !rowItem.modelData.hasChildren
                            width: 5
                            height: 5
                            radius: 3
                            color: rowItem.isPin ? Theme.brand : Theme.fgFaint
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: rowItem.modelData.label
                        color: rowItem.isPin
                            ? (rowItem.isSelected ? Theme.brandInk : Theme.fgBase)
                            : Theme.fgStrong
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsXs
                        font.weight: rowItem.isPin ? Font.Normal : Font.DemiBold
                        elide: Text.ElideRight
                    }

                    // 可选徽标（工具自定义提示，如推荐 / 谨慎）
                    Rectangle {
                        visible: rowItem.modelData.badge.length > 0
                        Layout.preferredWidth: badgeText.implicitWidth + 10
                        Layout.preferredHeight: 17
                        radius: Theme.rSm
                        color: rowItem.modelData.tone === "warning" ? Theme.warningTint : Theme.brandTint
                        Text {
                            id: badgeText
                            anchors.centerIn: parent
                            text: rowItem.modelData.badge
                            color: rowItem.modelData.tone === "warning" ? Theme.warning : Theme.brandInk
                            font.family: Theme.fontUi
                            font.pixelSize: 9
                        }
                    }

                    // 数据类型标签
                    Rectangle {
                        visible: rowItem.isPin && rowItem.modelData.type.length > 0
                        Layout.preferredWidth: 54
                        Layout.preferredHeight: 17
                        radius: Theme.rSm
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.strokeBase
                        Text {
                            anchors.centerIn: parent
                            text: rowItem.modelData.type
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                        }
                    }

                    // 当前值
                    Text {
                        visible: rowItem.isPin
                        Layout.preferredWidth: 84
                        horizontalAlignment: Text.AlignRight
                        text: rowItem.modelData.value.length > 0 ? rowItem.modelData.value : "--"
                        color: Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if(rowItem.modelData.hasChildren){
                            picker.toggleNode(rowItem.modelData.id)
                        }else if(rowItem.modelData.key.length > 0){
                            picker.currentKey = rowItem.modelData.key
                            picker.picked(rowItem.modelData.key)
                            picker.close()
                        }
                    }
                }
            }
        }

        // ---- 空态 ----
        Item {
            visible: picker.rows.length === 0
            anchors.left: parent.left
            anchors.right: parent.right
            height: visible ? 52 : 0
            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: picker.emptyText
                color: Theme.fgFaint
                font.family: Theme.fontUi
                font.pixelSize: Theme.fs2xs
            }
        }

        // ---- 底部操作 ----
        Rectangle {
            visible: picker.allowClear
            anchors.left: parent.left
            anchors.right: parent.right
            height: visible ? 34 : 0
            color: Theme.bgSubtle
            border.width: 1
            border.color: Theme.strokeSubtle

            Item {
                anchors.fill: parent
                visible: picker.allowClear
                Rectangle {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: clearRow.implicitWidth + 12
                    height: 22
                    radius: Theme.rSm
                    color: clearMouse.containsMouse ? Theme.bgHover : "transparent"
                    Row {
                        id: clearRow
                        anchors.centerIn: parent
                        spacing: 4
                        AgvIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 9
                            height: 9
                            name: "cross"
                            color: Theme.fgMuted
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Clear link")
                            color: Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                        }
                    }
                    MouseArea {
                        id: clearMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: picker.clearLink()
                    }
                }
            }
        }
    }
}
