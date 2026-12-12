import QtQuick
import AgvUiKit 1.0

// 品牌标记：取景框 + 检测靶心，与设计稿的 #mark 同构。
Canvas {
    id: mark
    implicitWidth: 25
    implicitHeight: 25
    antialiasing: true
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    property color frameColor: Theme.brand
    property color targetColor: Theme.danger

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        var s = Math.min(width / 32, height / 32)
        ctx.save()
        ctx.scale(s, s)
        ctx.strokeStyle = frameColor
        ctx.lineWidth = 2
        ctx.lineCap = "square"
        ctx.beginPath()
        ctx.path = "M4 10V4h6M22 4h6v6M4 22v6h6M22 28h6v-6"
        ctx.stroke()
        ctx.beginPath()
        ctx.path = "M9 9h14v14H9z"
        ctx.stroke()

        ctx.fillStyle = targetColor
        ctx.beginPath()
        ctx.path = "M13.6 16a2.4 2.4 0 1 1 4.8 0a2.4 2.4 0 1 1-4.8 0z"
        ctx.fill()
        ctx.strokeStyle = targetColor
        ctx.lineWidth = 1.5
        ctx.beginPath()
        ctx.path = "M16 11v3M16 18v3M11 16h3M18 16h3"
        ctx.stroke()
        ctx.restore()
    }
}
