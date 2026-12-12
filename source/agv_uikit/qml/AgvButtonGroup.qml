import QtQuick

// 共享按钮组：管理 AgvRadioButton / AgvToggleButton 的互斥选择，不绑定 Qt Quick Controls 类型。
QtObject {
    id: group
    property var buttons: []
    property var checkedButton: null

    function register(button) {
        if(!button || buttons.indexOf(button) >= 0)
            return
        buttons.push(button)
        if(button.checked)
            select(button)
    }

    function unregister(button) {
        var index = buttons.indexOf(button)
        if(index >= 0)
            buttons.splice(index, 1)
        if(checkedButton === button)
            checkedButton = null
    }

    function select(button) {
        buttons.forEach(function(item){
            if(item !== button)
                item.checked = false
        })
        checkedButton = button
    }
}
