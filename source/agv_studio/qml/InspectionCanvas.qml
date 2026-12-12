import QtQuick
import AgvUiKit 1.0

// 取景器渲染：2D 灰度连接器视图 / 3D 高度图。
// 全部用 Canvas 绘制，随舞台尺寸缩放；检测框、十字线、读数都由属性驱动。
Canvas {
    id: view
    property string viewMode: "2d"
    property bool showBox: true
    property bool showCross: true
    property real crossX: 0.51
    property real crossY: 0.34
    property string scoreText: "0.97"
    property string defectsText: "1"
    property string elapsedText: "23.4 ms"
    property string positionText: "326, 142"

    antialiasing: true
    onViewModeChanged: requestPaint()
    onShowBoxChanged: requestPaint()
    onShowCrossChanged: requestPaint()
    onCrossXChanged: requestPaint()
    onCrossYChanged: requestPaint()
    onScoreTextChanged: requestPaint()
    onDefectsTextChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    function beginScene(ctx) {
        var pad = 6
        var s = Math.min((width - pad * 2) / 640, (height - pad * 2) / 420)
        var ox = (width - 640 * s) / 2
        var oy = (height - 420 * s) / 2
        ctx.save()
        ctx.translate(ox, oy)
        ctx.scale(s, s)
        return s
    }

    function mono(ctx, size, color, align) {
        ctx.font = size + "px Consolas, monospace"
        ctx.fillStyle = color
        ctx.textAlign = align === undefined ? "left" : align
    }

    function draw2d(ctx, pressed) {
        ctx.fillStyle = "#0D171B"
        ctx.fillRect(0, 0, 640, 420)
        // 取景网格
        ctx.strokeStyle = "#1B2C33"
        ctx.lineWidth = 1
        for(var gx = 0; gx <= 640; gx += 40){
            ctx.beginPath()
            ctx.moveTo(gx, 0)
            ctx.lineTo(gx, 420)
            ctx.stroke()
        }
        for(var gy = 0; gy <= 420; gy += 40){
            ctx.beginPath()
            ctx.moveTo(0, gy)
            ctx.lineTo(640, gy)
            ctx.stroke()
        }

        // 连接器本体
        ctx.fillStyle = "#2C3B41"
        ctx.fillRect(118, 96, 404, 228)
        ctx.strokeStyle = "#51666D"
        ctx.lineWidth = 1.5
        ctx.strokeRect(118, 96, 404, 228)
        ctx.fillStyle = "#233237"
        ctx.fillRect(132, 110, 376, 200)
        ctx.strokeStyle = "#3E545B"
        ctx.lineWidth = 1
        ctx.strokeRect(132, 110, 376, 200)

        // 两排金色针脚
        for(var i = 0; i < 12; ++i){
            var px = 140 + i * 31
            ctx.fillStyle = "#C9A55C"
            ctx.fillRect(px, 128, 18, 28)
            ctx.fillStyle = "#A88749"
            ctx.fillRect(px, 146, 18, 10)
            ctx.fillStyle = "#C9A55C"
            ctx.fillRect(px, 264, 18, 28)
            ctx.fillStyle = "#A88749"
            ctx.fillRect(px, 282, 18, 10)
        }

        // 搜索 ROI
        ctx.strokeStyle = "#3FC2C8"
        ctx.lineWidth = 1.6
        ctx.setLineDash([9, 6])
        ctx.strokeRect(110, 88, 420, 244)
        ctx.setLineDash([])

        // 缺陷框与标签：只有本帧确有缺陷时才出现
        var hasDefect = defectsText !== "0" && defectsText !== ""
        if(showBox && hasDefect){
            ctx.strokeStyle = "#FF6A52"
            ctx.lineWidth = 2
            ctx.strokeRect(316, 120, 40, 44)
            ctx.fillStyle = "#FF6A52"
            ctx.fillRect(313, 117, 9, 2)
            ctx.fillRect(313, 117, 2, 9)
            ctx.fillRect(350, 165, 9, 2)
            ctx.fillRect(357, 158, 2, 9)
            ctx.fillStyle = "#FF6A52"
            ctx.fillRect(316, 100, 96, 16)
            mono(ctx, 10, "#0D171B")
            ctx.fillText("NG · PIN 07", 320, 112)
        }

        // 尺寸标注
        ctx.strokeStyle = "#8FB0B4"
        ctx.lineWidth = 1
        ctx.beginPath()
        ctx.moveTo(118, 348)
        ctx.lineTo(522, 348)
        ctx.moveTo(118, 343)
        ctx.lineTo(118, 353)
        ctx.moveTo(522, 343)
        ctx.lineTo(522, 353)
        ctx.stroke()
        ctx.fillStyle = "#8FB0B4"
        ctx.beginPath()
        ctx.moveTo(118, 348)
        ctx.lineTo(126, 344)
        ctx.lineTo(126, 352)
        ctx.closePath()
        ctx.fill()
        ctx.beginPath()
        ctx.moveTo(522, 348)
        ctx.lineTo(514, 344)
        ctx.lineTo(514, 352)
        ctx.closePath()
        ctx.fill()
        mono(ctx, 11, "#8FB0B4", "center")
        ctx.fillText("12.04 mm", 320, 372)

        // 取景器四角标记
        ctx.strokeStyle = "#3FC2C8"
        ctx.lineWidth = 1
        ctx.beginPath()
        ctx.moveTo(320, 52)
        ctx.lineTo(320, 74)
        ctx.moveTo(320, 346)
        ctx.lineTo(320, 368)
        ctx.moveTo(62, 210)
        ctx.lineTo(86, 210)
        ctx.moveTo(554, 210)
        ctx.lineTo(566, 210)
        ctx.stroke()

        // 读数
        mono(ctx, 10, "#9CBFC3")
        ctx.fillText("CAM 01 / 1280×960", 16, 26)
        mono(ctx, 10, "#9CBFC3", "right")
        ctx.fillText(elapsedText, 624, 26)
        var pos = positionText.split(",")
        var posX = pos.length > 0 ? pos[0].trim() : "0"
        var posY = pos.length > 1 ? pos[1].trim() : "0"
        mono(ctx, 10, "#9CBFC3")
        ctx.fillText("MATCH " + scoreText + "  /  X " + posX + "  Y " + posY, 16, 404)
        mono(ctx, 10, "#FF6A52", "right")
        ctx.fillStyle = hasDefect ? "#FF6A52" : "#3EE6A8"
        ctx.fillText(defectsText + " DEFECT", 624, 404)

        if(showCross){
            var cx = crossX * 640
            var cy = crossY * 420
            ctx.strokeStyle = "rgba(63,194,200,0.36)"
            ctx.lineWidth = 1
            ctx.setLineDash([4, 4])
            ctx.beginPath()
            ctx.moveTo(cx, 0)
            ctx.lineTo(cx, 420)
            ctx.moveTo(0, cy)
            ctx.lineTo(640, cy)
            ctx.stroke()
            ctx.setLineDash([])
        }
    }

    function draw3d(ctx) {
        ctx.fillStyle = "#0D171B"
        ctx.fillRect(0, 0, 640, 420)

        // 透视线
        ctx.strokeStyle = "#17282E"
        ctx.lineWidth = 1
        for(var i = -8; i < 24; ++i){
            ctx.beginPath()
            ctx.moveTo(i * 48, 420)
            ctx.lineTo(i * 48 + 260, 190)
            ctx.stroke()
        }
        for(var j = 0; j < 10; ++j){
            ctx.beginPath()
            ctx.moveTo(20, 200 + j * 26)
            ctx.lineTo(620, 100 + j * 26)
            ctx.stroke()
        }

        // 平台三面
        ctx.fillStyle = "#233237"
        ctx.strokeStyle = "#51666D"
        ctx.lineWidth = 1.5
        ctx.beginPath()
        ctx.moveTo(200, 140)
        ctx.lineTo(464, 272)
        ctx.lineTo(426, 302)
        ctx.lineTo(162, 170)
        ctx.closePath()
        ctx.fill()
        ctx.stroke()

        ctx.fillStyle = "#1B2C33"
        ctx.strokeStyle = "#3E545B"
        ctx.lineWidth = 1
        ctx.beginPath()
        ctx.moveTo(162, 170)
        ctx.lineTo(426, 302)
        ctx.lineTo(426, 320)
        ctx.lineTo(162, 188)
        ctx.closePath()
        ctx.fill()
        ctx.stroke()

        ctx.fillStyle = "#142329"
        ctx.beginPath()
        ctx.moveTo(426, 302)
        ctx.lineTo(464, 272)
        ctx.lineTo(464, 290)
        ctx.lineTo(426, 320)
        ctx.closePath()
        ctx.fill()
        ctx.stroke()

        // 两排针脚的等轴测块
        for(var p = 0; p < 8; ++p){
            var bx = 206 + p * 22
            var by = 134 + p * 11
            ctx.fillStyle = "#C9A55C"
            ctx.beginPath()
            ctx.moveTo(bx, by)
            ctx.lineTo(bx + 13, by + 6)
            ctx.lineTo(bx + 13, by + 24)
            ctx.lineTo(bx, by + 18)
            ctx.closePath()
            ctx.fill()
            ctx.strokeStyle = "#A88749"
            ctx.lineWidth = 0.6
            ctx.stroke()
            ctx.fillStyle = "#E0BC6A"
            ctx.beginPath()
            ctx.moveTo(bx, by)
            ctx.lineTo(bx + 13, by + 6)
            ctx.lineTo(bx + 3, by + 12)
            ctx.lineTo(bx - 10, by + 6)
            ctx.closePath()
            ctx.fill()
            ctx.stroke()
        }

        // 高度 ROI
        ctx.strokeStyle = "#3FC2C8"
        ctx.lineWidth = 1.6
        ctx.setLineDash([9, 6])
        ctx.beginPath()
        ctx.moveTo(190, 128)
        ctx.lineTo(470, 268)
        ctx.lineTo(430, 310)
        ctx.lineTo(150, 170)
        ctx.closePath()
        ctx.stroke()
        ctx.setLineDash([])

        // 缺陷标注
        var hasDefect = defectsText !== "0" && defectsText !== ""
        if(showBox && hasDefect){
            ctx.fillStyle = "#FF6A52"
            ctx.fillRect(344, 82, 106, 17)
            mono(ctx, 10, "#0D171B", "center")
            ctx.fillText("NG · PIN 07", 397, 94)
            ctx.strokeStyle = "#FF6A52"
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(397, 99)
            ctx.lineTo(397, 124)
            ctx.lineTo(348, 148)
            ctx.stroke()
        }

        // 深度色标
        var grad = ctx.createLinearGradient(0, 288, 0, 92)
        grad.addColorStop(0, "#2DE2E6")
        grad.addColorStop(0.55, "#9B8CFF")
        grad.addColorStop(1, "#FF5C47")
        ctx.fillStyle = grad
        ctx.fillRect(570, 92, 11, 196)
        ctx.strokeStyle = "#3E545B"
        ctx.lineWidth = 1
        ctx.strokeRect(570, 92, 11, 196)
        mono(ctx, 10, "#9CBFC3")
        ctx.fillText("1.60", 588, 98)
        ctx.fillText("1.51", 588, 196)
        ctx.fillText("1.42", 588, 294)
        ctx.fillText("Z / mm", 570, 308)

        mono(ctx, 10, "#9CBFC3")
        ctx.fillText("CAM 03 / DEPTH MAP 1280×960", 16, 26)
        mono(ctx, 10, "#9CBFC3", "right")
        ctx.fillText(elapsedText, 624, 26)
        mono(ctx, 10, "#9CBFC3")
        ctx.fillText("HEIGHT MAP  /  X 326  Y 142  Z 1.42", 16, 404)
        mono(ctx, 10, hasDefect ? "#FF6A52" : "#3EE6A8", "right")
        ctx.fillText(defectsText + " DEFECT", 624, 404)

        if(showCross){
            var cx = crossX * 640
            var cy = crossY * 420
            ctx.strokeStyle = "rgba(63,194,200,0.36)"
            ctx.lineWidth = 1
            ctx.setLineDash([4, 4])
            ctx.beginPath()
            ctx.moveTo(cx, 0)
            ctx.lineTo(cx, 420)
            ctx.moveTo(0, cy)
            ctx.lineTo(640, cy)
            ctx.stroke()
            ctx.setLineDash([])
        }
    }

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        beginScene(ctx)
        if(viewMode === "3d")
            draw3d(ctx)
        else
            draw2d(ctx)
        ctx.restore()
    }
}
