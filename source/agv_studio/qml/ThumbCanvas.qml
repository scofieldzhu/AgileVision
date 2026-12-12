import QtQuick
import AgvUiKit 1.0

// 模板缩略图：一帧极简的连接器取景，用于参数面板。
Canvas {
    property color accent: Theme.viewportAccent
    onAccentChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        ctx.fillStyle = Theme.viewport
        ctx.fillRect(0, 0, width, height)
        ctx.strokeStyle = Theme.strokeBase
        ctx.lineWidth = 1
        ctx.strokeRect(0.5, 0.5, width - 1, height - 1)
        var bodyW = width * 0.62
        var bodyH = height * 0.58
        var bx = (width - bodyW) / 2
        var by = (height - bodyH) / 2
        ctx.fillStyle = "#2C3B41"
        ctx.fillRect(bx, by, bodyW, bodyH)
        ctx.strokeStyle = accent
        ctx.lineWidth = 1
        ctx.strokeRect(bx - 2, by - 2, bodyW + 4, bodyH + 4)
        ctx.fillStyle = "#C9A55C"
        var pinW = Math.max(2, bodyW / 10)
        var pinH = Math.max(3, bodyH / 4)
        for(var i = 0; i < 6; ++i){
            ctx.fillRect(bx + 3 + i * (pinW + 2), by + 3, pinW, pinH)
            ctx.fillRect(bx + 3 + i * (pinW + 2), by + bodyH - pinH - 3, pinW, pinH)
        }
    }
}
