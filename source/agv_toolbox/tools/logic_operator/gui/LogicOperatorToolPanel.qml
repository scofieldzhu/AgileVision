pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AgvUiKit 1.0

// LogicOperatorTool 的 QML 配置面板：运算类型 / 运算数据 / 运行结果 / 执行栏。
// 布局与样式依据海康 VisionMaster「逻辑」算子效果图，配色与控件全部来自 AgvUiKit。
//
// 开发者接入契约（toolController 为 QObject，属性与方法名如下）：
//   read/write property string operation           // "AND" | "OR" | "NOT" | "NAND" | "NOR"
//   read/write property var    dataBindings        // QStringList：每条数据订阅的 "工具名.引脚名"，空串表示未绑定
//   readonly  property var    inputCandidates      // QVariantList：{ key, type, recommended, value }
//   readonly  property var    inputValues          // QVariantList：与 dataBindings 等长的当前值文本
//   read/write property bool  continuous           // 连续执行开关
//   readonly  property bool   hasRun               // 是否已执行
//   readonly  property bool   resultOk             // 运算结果（true=OK / false=NG）
//   readonly  property int    moduleStatus         // 模块状态：1=OK / 0=NG
//   readonly  property int    resultBool           // 运算结果（BOOL）：1 / 0
//   readonly  property string resultString         // 运算结果（STRING）："OK" / "NG"
//   Q_INVOKABLE void bindData(int index, const QString& key);
//   Q_INVOKABLE void addData();
//   Q_INVOKABLE void removeData(int index);
//   Q_INVOKABLE void runOnce();
//   Q_INVOKABLE void setContinuous(bool value);
//   Q_INVOKABLE void confirm();                    // 可选：确认并关闭参数窗
//   Q_INVOKABLE void cancel();                     // 可选：取消并关闭参数窗
//
// previewMode=true 且 toolController 为空时，面板使用内置示例数据展示样式，便于纯界面预览。

AgvPanel {
    id: root
    required property var toolController
    property bool previewMode: false

    title: qsTr("LogicOperator")
    sideText: root.operationId

    // 运算类型五项与 VM 手册一致；ID 由控制器持久化，显示名只用于界面。
    readonly property var operationIds: ["AND", "OR", "NOT", "NAND", "NOR"]
    readonly property var operationNames: [qsTr("AND"), qsTr("OR"), qsTr("NOT"), qsTr("NAND"), qsTr("NOR")]
    readonly property var operationHints: [
        qsTr("All inputs are true"),
        qsTr("At least one input is true"),
        qsTr("Invert a single input"),
        qsTr("Not all inputs are true"),
        qsTr("All inputs are false")
    ]
    readonly property var operationExprs: [
        "D1 ∧ D2 ∧ … ∧ Dn",
        "D1 ∨ D2 ∨ … ∨ Dn",
        "¬D1",
        "¬(D1 ∧ D2 ∧ … ∧ Dn)",
        "¬(D1 ∨ D2 ∨ … ∨ Dn)"
    ]

    // 非运算只接受 1 个输入；其余至少 2 个、最多 6 个。
    readonly property int minDataCount: root.operationId === "NOT" ? 1 : 2
    readonly property int maxDataCount: root.operationId === "NOT" ? 1 : 6

    // 控制器优先；previewMode 下退回示例数据，未挂控制器时给出空态。
    property string previewOperation: "AND"
    property var previewBindings: [
        qsTr("Size Check 1.Pass"),
        qsTr("Appearance Check 1.Pass"),
        qsTr("Position Check 1.Pass")
    ]
    property bool previewHasRun: false
    property bool previewResultOk: false
    property bool previewContinuous: false
    readonly property var demoCandidates: [
        { key: qsTr("Size Check 1.Pass"), type: "BOOL", recommended: true, value: "1" },
        { key: qsTr("Appearance Check 1.Pass"), type: "BOOL", recommended: true, value: "1" },
        { key: qsTr("Position Check 1.Pass"), type: "BOOL", recommended: true, value: "0" },
        { key: qsTr("Condition Check 1.Verdict"), type: "BOOL", recommended: true, value: "1" },
        { key: qsTr("Circle Find 1.Module Status"), type: "INT", recommended: false, value: "1" },
        { key: qsTr("Line Find 1.Module Status"), type: "INT", recommended: false, value: "1" },
        { key: qsTr("Appearance Check 1.Defect Count"), type: "INT", recommended: false, value: "2" }
    ]

    readonly property string operationId: toolController ? toolController.operation : (previewMode ? previewOperation : "AND")
    readonly property int operationIndex: Math.max(0, root.operationIds.indexOf(root.operationId))
    readonly property var dataBindings: toolController ? toolController.dataBindings : (previewMode ? previewBindings : [])
    readonly property var inputCandidates: toolController ? toolController.inputCandidates : (previewMode ? demoCandidates : [])
    readonly property var inputValues: toolController ? toolController.inputValues : (previewMode ? demoValues : [])
    readonly property var demoValues: {
        var values = [];
        for(var i = 0; i < root.dataBindings.length; ++i){
            var bound = root.dataBindings[i];
            var text = "--";
            for(var j = 0; j < root.demoCandidates.length; ++j){
                if(root.demoCandidates[j].key === bound){
                    text = root.demoCandidates[j].value;
                    break;
                }
            }
            values.push(text);
        }
        return values;
    }
    readonly property bool continuous: toolController ? toolController.continuous : (previewMode ? previewContinuous : false)
    readonly property bool hasRun: toolController ? toolController.hasRun : (previewMode ? previewHasRun : false)
    readonly property bool resultOk: toolController ? toolController.resultOk : (previewMode ? previewResultOk : false)
    readonly property int moduleStatus: toolController ? toolController.moduleStatus : (previewMode ? (previewResultOk ? 1 : 0) : 0)
    readonly property int resultBool: toolController ? toolController.resultBool : (previewMode ? (previewResultOk ? 1 : 0) : 0)
    readonly property string resultString: toolController ? toolController.resultString : (previewMode ? (previewResultOk ? "OK" : "NG") : "")

    // ---- 面板交互出口：有控制器时写控制器，否则在 previewMode 下只更新本地预览态 ----
    function setOperation(id) {
        if(root.operationId === id){
            return;
        }
        if(toolController){
            toolController.operation = id;
        }else if(previewMode){
            previewOperation = id;
            if(id === "NOT" && previewBindings.length > 1){
                previewBindings = [previewBindings[0]];
            }
        }
        subscribePopup.close();
    }

    function bindData(index, key) {
        if(toolController){
            toolController.bindData(index, key);
        }else if(previewMode){
            var next = previewBindings.slice();
            next[index] = key;
            previewBindings = next;
        }
        subscribePopup.close();
    }

    function addData() {
        if(root.operationId === "NOT" || root.dataBindings.length >= root.maxDataCount){
            return;
        }
        if(toolController){
            toolController.addData();
        }else if(previewMode){
            var next = previewBindings.slice();
            next.push("");
            previewBindings = next;
        }
    }

    function removeData(index) {
        if(root.operationId === "NOT" || root.dataBindings.length <= root.minDataCount){
            return;
        }
        if(toolController){
            toolController.removeData(index);
        }else if(previewMode){
            var next = previewBindings.slice();
            next.splice(index, 1);
            previewBindings = next;
        }
        subscribePopup.close();
    }

    function setContinuous(value) {
        if(toolController){
            toolController.setContinuous(value);
        }else if(previewMode){
            previewContinuous = value;
        }
    }

    function runOnce() {
        if(toolController){
            toolController.runOnce();
        }else if(previewMode){
            var bools = [];
            for(var i = 0; i < root.demoValues.length; ++i){
                bools.push(Number(root.demoValues[i]) !== 0);
            }
            var allTrue = bools.length > 0 && bools.every(function(v){ return v; });
            var anyTrue = bools.some(function(v){ return v; });
            switch(root.operationId){
                case "AND":  previewResultOk = allTrue; break;
                case "OR":   previewResultOk = anyTrue; break;
                case "NOT":  previewResultOk = bools.length > 0 && !bools[0]; break;
                case "NAND": previewResultOk = !allTrue; break;
                case "NOR":  previewResultOk = !anyTrue; break;
                default:     previewResultOk = false; break;
            }
            previewHasRun = true;
        }
    }

    function confirm() {
        if(toolController && toolController.confirm){
            toolController.confirm();
        }else{
            root.runOnce();
        }
    }

    function cancel() {
        if(toolController && toolController.cancel){
            toolController.cancel();
        }
    }

    // ---------- 主体滚动区 ----------
    Flickable {
        id: scroll
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: footer.top
        anchors.bottomMargin: Theme.sp2
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + Theme.sp2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: contentColumn
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: Theme.sp3

            // ---- 01 运算类型 ----
            AgvLabel {
                text: qsTr("OPERATION TYPE")
                variant: "section"
            }

            GridLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                columns: 5
                rowSpacing: Theme.sp2
                columnSpacing: Theme.sp2

                Repeater {
                    model: root.operationIds
                    Rectangle {
                        id: opCell
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        radius: Theme.rSm
                        readonly property bool selected: opCell.index === root.operationIndex
                        color: opCell.selected ? Theme.brandTint : (opMouse.containsMouse ? Theme.bgHover : Theme.bgSubtle)
                        border.width: 1
                        border.color: opCell.selected ? Theme.brand : Theme.strokeBase

                        Text {
                            anchors.centerIn: parent
                            text: root.operationIds[opCell.index] + " " + root.operationNames[opCell.index]
                            color: opCell.selected ? Theme.brandInk : Theme.fgBase
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                            font.weight: opCell.selected ? Font.Bold : Font.DemiBold
                        }
                        MouseArea {
                            id: opMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.setOperation(root.operationIds[opCell.index])
                        }
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 28
                radius: Theme.rSm
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeSubtle

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 9
                    spacing: Theme.sp2
                    Text {
                        text: qsTr("Condition")
                        color: Theme.fgFaint
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fs2xs
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.operationHints[root.operationIndex]
                        color: Theme.brandInk
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        text: root.operationExprs[root.operationIndex]
                        color: Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                    }
                }
            }

            // ---- 02 运算数据 ----
            AgvLabel {
                text: qsTr("INPUT DATA")
                variant: "section"
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                // 表头 26 + 数据行 34×n + 底栏 32 + 描边 2
                height: 26 + Math.max(1, root.dataBindings.length) * 34 + 32 + 2
                radius: Theme.rSm
                color: Theme.bgCanvas
                border.width: 1
                border.color: Theme.strokeBase
                clip: true

                Column {
                    anchors.fill: parent

                    // 表头
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 26
                        color: Theme.bgSubtle
                        border.width: 1
                        border.color: Theme.strokeSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 9
                            anchors.rightMargin: 9
                            Text {
                                Layout.preferredWidth: 56
                                text: qsTr("Item")
                                color: Theme.fgMuted
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fs2xs
                                font.weight: Font.DemiBold
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Subscribed upstream output")
                                color: Theme.fgMuted
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fs2xs
                                font.weight: Font.DemiBold
                            }
                            Text {
                                Layout.preferredWidth: 44
                                horizontalAlignment: Text.AlignHCenter
                                text: qsTr("Value")
                                color: Theme.fgMuted
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fs2xs
                                font.weight: Font.DemiBold
                            }
                            Item { Layout.preferredWidth: 44 }
                        }
                    }

                    Repeater {
                        model: root.dataBindings
                        Rectangle {
                            id: dataRow
                            required property int index
                            required property string modelData
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 34
                            color: "transparent"
                            border.width: 1
                            border.color: Theme.strokeSubtle
                            readonly property string boundKey: dataRow.modelData
                            readonly property string valueText: dataRow.index < root.inputValues.length ? String(root.inputValues[dataRow.index]) : "--"
                            readonly property bool valueTrue: Number(dataRow.valueText) !== 0

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 9
                                anchors.rightMargin: 6
                                spacing: Theme.sp2

                                Text {
                                    Layout.preferredWidth: 56
                                    text: qsTr("Data") + " " + (dataRow.index + 1)
                                    color: Theme.fgMuted
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fs2xs
                                    font.weight: Font.DemiBold
                                }

                                // 订阅输出框：点击弹出前序模块输出选择器
                                Rectangle {
                                    id: bindField
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 26
                                    radius: Theme.rSm
                                    color: Theme.bgInput
                                    border.width: 1
                                    border.color: bindMouse.containsMouse ? Theme.brand : Theme.strokeBase

                                    Text {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 8
                                        anchors.right: chevron.left
                                        anchors.rightMargin: 6
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: dataRow.boundKey.length > 0 ? dataRow.boundKey : qsTr("Click to subscribe")
                                        color: dataRow.boundKey.length > 0 ? Theme.fgStrong : Theme.fgFaint
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fs2xs
                                        elide: Text.ElideRight
                                    }
                                    AgvIcon {
                                        id: chevron
                                        anchors.right: parent.right
                                        anchors.rightMargin: 7
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 10
                                        height: 10
                                        name: "chevron-right"
                                        rotation: 90
                                        color: Theme.fgMuted
                                    }
                                    MouseArea {
                                        id: bindMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            var pos = root.mapFromItem(bindField, 0, bindField.height + 4);
                                            subscribePopup.openFor(dataRow.index, pos.x, pos.y);
                                        }
                                    }
                                }

                                Text {
                                    Layout.preferredWidth: 44
                                    horizontalAlignment: Text.AlignHCenter
                                    text: dataRow.valueText
                                    color: dataRow.boundKey.length === 0 || dataRow.valueText === "--" ? Theme.fgFaint
                                          : (dataRow.valueTrue ? Theme.success : Theme.danger)
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fsXs
                                    font.weight: Font.Bold
                                }

                                Row {
                                    Layout.preferredWidth: 44
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 2
                                    Item {
                                        width: 20
                                        height: 20
                                        AgvIcon {
                                            anchors.centerIn: parent
                                            width: 13
                                            height: 13
                                            name: "output"
                                            color: Theme.brandInk
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                var pos = root.mapFromItem(bindField, 0, bindField.height + 4);
                                                subscribePopup.openFor(dataRow.index, pos.x, pos.y);
                                            }
                                        }
                                    }
                                    Item {
                                        visible: root.operationId !== "NOT" && root.dataBindings.length > root.minDataCount
                                        width: 20
                                        height: 20
                                        AgvIcon {
                                            anchors.centerIn: parent
                                            width: 11
                                            height: 11
                                            name: "cross"
                                            color: Theme.fgMuted
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.removeData(dataRow.index)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 列表底栏
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 32
                        color: Theme.bgSubtle
                        border.width: 1
                        border.color: Theme.strokeSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 9
                            AgvButton {
                                text: qsTr("Add Data")
                                iconName: "layers"
                                enabled: root.operationId !== "NOT" && root.dataBindings.length < root.maxDataCount
                                onClicked: root.addData()
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignRight
                                text: root.operationId === "NOT"
                                      ? qsTr("NOT accepts exactly 1 input")
                                      : qsTr("At least %1 · up to %2 inputs").arg(root.minDataCount).arg(root.maxDataCount)
                                color: Theme.fgFaint
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fs2xs
                            }
                        }
                    }
                }
            }

            // 判定来源守卫提示：区分「检测判定」与「模块执行状态」
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 46
                radius: Theme.rSm
                color: Theme.warningTint
                border.width: 1
                border.color: Theme.strokeSubtle

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 3
                    color: Theme.warning
                }
                AgvIcon {
                    x: 10
                    y: 8
                    width: 13
                    height: 13
                    name: "defect"
                    color: Theme.warning
                }
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 30
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Bind boolean verdicts, not raw values. Use Condition Check first. Module execution status is not product pass/fail.")
                    color: Theme.fgBase
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    wrapMode: Text.WordWrap
                    lineHeight: 1.35
                }
            }

            // ---- 03 运行结果 ----
            AgvLabel {
                text: qsTr("MODULE RESULT")
                variant: "section"
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 56
                radius: Theme.rMd
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeBase

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: Theme.sp3

                    Rectangle {
                        Layout.preferredWidth: 68
                        Layout.preferredHeight: 40
                        radius: Theme.rSm
                        color: !root.hasRun ? Theme.bgInput : (root.resultOk ? Theme.successTint : Theme.dangerTint)
                        border.width: 1
                        border.color: !root.hasRun ? Theme.strokeBase : (root.resultOk ? Theme.success : Theme.danger)
                        Column {
                            anchors.centerIn: parent
                            spacing: 1
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: !root.hasRun ? "--" : (root.resultOk ? "OK" : "NG")
                                color: !root.hasRun ? Theme.fgFaint : (root.resultOk ? Theme.success : Theme.danger)
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fsXl
                                font.weight: Font.Bold
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTr("RESULT")
                                color: Theme.fgFaint
                                font.family: Theme.fontMono
                                font.pixelSize: 9
                                font.letterSpacing: 0.6
                            }
                        }
                    }

                    Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: Theme.strokeBase }

                    Column {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2
                        Text {
                            text: qsTr("Module Status (int)")
                            color: Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                        }
                        Text {
                            text: !root.hasRun ? qsTr("Not run") : (root.moduleStatus + (root.resultOk ? " · OK" : " · NG"))
                            color: !root.hasRun ? Theme.fgFaint : (root.resultOk ? Theme.success : Theme.danger)
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsSm
                            font.weight: Font.Bold
                        }
                    }

                    Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: Theme.strokeBase }

                    Column {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2
                        Text {
                            text: qsTr("Result (BOOL)")
                            color: Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                        }
                        Text {
                            text: !root.hasRun ? "--" : String(root.resultBool)
                            color: !root.hasRun ? Theme.fgFaint : (root.resultOk ? Theme.success : Theme.danger)
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsSm
                            font.weight: Font.Bold
                        }
                    }

                    Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: Theme.strokeBase }

                    Column {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 2
                        Text {
                            text: qsTr("Result (STRING)")
                            color: Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                        }
                        Text {
                            text: !root.hasRun ? "--" : root.resultString
                            color: !root.hasRun ? Theme.fgFaint : (root.resultOk ? Theme.success : Theme.danger)
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsSm
                            font.weight: Font.Bold
                        }
                    }
                }
            }
        }
    }

    // ---------- 底部 VM 风格执行栏 ----------
    RowLayout {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 40
        spacing: Theme.sp2

        AgvCheckBox {
            text: qsTr("Continuous execution")
            checked: root.continuous
            onToggled: (value) => root.setContinuous(value)
        }
        Item { Layout.fillWidth: true }
        AgvButton {
            text: qsTr("Reset")
            onClicked: {
                if(root.toolController && root.toolController.reset){
                    toolController.reset();
                }else if(previewMode){
                    previewOperation = "AND";
                    previewBindings = [demoCandidates[0].key, demoCandidates[1].key, demoCandidates[2].key];
                    previewHasRun = false;
                    previewContinuous = false;
                }
            }
        }
        AgvButton {
            text: qsTr("Execute")
            iconName: "play"
            variant: "primary"
            onClicked: root.runOnce()
        }
        AgvButton {
            text: qsTr("Confirm")
            iconName: "check"
            onClicked: root.confirm()
        }
        AgvButton {
            text: qsTr("Cancel")
            variant: "ghost"
            onClicked: root.cancel()
        }
    }

    // ---------- 订阅数据浮层 ----------
    Popup {
        id: subscribePopup
        parent: root
        width: Math.min(360, root.width - 20)
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        property int rowIndex: 0

        function openFor(index, x, y) {
            rowIndex = index;
            subscribePopup.x = Math.max(0, Math.min(x, root.width - subscribePopup.width - 8));
            subscribePopup.y = Math.max(0, Math.min(y, root.height - 220));
            subscribePopup.open();
        }

        background: Rectangle {
            radius: Theme.rMd
            color: Theme.bgPanel
            border.width: 2
            border.color: Theme.brand
        }

        contentItem: Column {
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 28
                color: Theme.brandTint
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Subscribe upstream output") + " · " + qsTr("Data") + " " + (subscribePopup.rowIndex + 1)
                    color: Theme.brandInk
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.Bold
                }
            }

            // 推荐组：布尔检测判定
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 24
                color: Theme.bgSubtle
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Inspection verdicts (recommended · BOOL)")
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.DemiBold
                }
            }
            Repeater {
                model: root.inputCandidates
                delegate: Item {
                    id: candidateRow
                    required property var modelData
                    visible: modelData.recommended
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: visible ? 28 : 0
                    SubscribeItem {
                        entry: candidateRow.modelData
                        caution: false
                        selected: root.dataBindings[subscribePopup.rowIndex] === candidateRow.modelData.key
                        onPicked: root.bindData(subscribePopup.rowIndex, candidateRow.modelData.key)
                    }
                }
            }

            // 谨慎组：模块执行状态 / 数值
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 24
                color: Theme.bgSubtle
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Module status / numbers (use with care)")
                    color: Theme.warning
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.DemiBold
                }
            }
            Repeater {
                model: root.inputCandidates
                delegate: Item {
                    id: cautionRow
                    required property var modelData
                    visible: !modelData.recommended
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: visible ? 28 : 0
                    SubscribeItem {
                        entry: cautionRow.modelData
                        caution: true
                        selected: root.dataBindings[subscribePopup.rowIndex] === cautionRow.modelData.key
                        onPicked: root.bindData(subscribePopup.rowIndex, cautionRow.modelData.key)
                    }
                }
            }
        }
    }

    component SubscribeItem: Item {
        id: item
        property var entry: ({})
        property bool caution: false
        property bool selected: false
        signal picked()

        anchors.left: parent.left
        anchors.right: parent.right
        height: 28

        Rectangle {
            anchors.fill: parent
            color: item.selected ? Theme.bgSelected : (mouse.containsMouse ? Theme.bgHover : "transparent")
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: tag.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: item.entry.key ? item.entry.key : ""
            color: item.selected ? Theme.brandInk : Theme.fgBase
            font.family: Theme.fontUi
            font.pixelSize: Theme.fs2xs
            elide: Text.ElideRight
        }
        Rectangle {
            id: tag
            anchors.right: valueText.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            radius: Theme.rSm
            color: "transparent"
            border.width: 1
            border.color: item.caution ? Theme.warning : Theme.strokeBase
            width: 58
            height: 17
            Text {
                anchors.centerIn: parent
                text: (item.caution ? qsTr("Care") : qsTr("Bool")) + " · " + (item.entry.type ? item.entry.type : "")
                color: item.caution ? Theme.warning : Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: 9
            }
        }
        Text {
            id: valueText
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: item.entry.value ? String(item.entry.value) : "--"
            color: item.caution ? Theme.fgMuted : (Number(item.entry.value) !== 0 ? Theme.success : Theme.danger)
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
            font.weight: Font.Bold
        }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: item.picked()
        }
    }
}
