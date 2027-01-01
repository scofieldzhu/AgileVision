import QtQuick

// 共享单色矢量图标：用 Canvas 的 SVG path 语法绘制，颜色可绑定主题，
// Studio 与工具面板共用同一套图标表，不依赖 QtSvg / QtQuick.Shapes。
Canvas {
    id: icon
    property string name: ""
    property color color: Theme.fgStrong
    property real strokeWidth: 1.7
    // pan 图标路径过长，拆成两段具名属性，避免单行超宽
    readonly property string panPathHead: "M9 11V5.5a1.5 1.5 0 0 1 3 0V10M12 10V4.5a1.5 1.5 0 0 1 3 0V10"
    readonly property string panPathTail: "M15 10V6a1.5 1.5 0 0 1 3 0v7c0 4-2.4 7-6.4 7-3 0-4.6-1.5-5.8-3.7L4 13.3a1.6 1.6 0 0 1 2.5-2L9 14"
    property var defs: ({
        "cam": { view: 24, paths: [
            { d: "M4 6h11a1.5 1.5 0 0 1 1.5 1.5v9a1.5 1.5 0 0 1-1.5 1.5H4a1.5 1.5 0 0 1-1.5-1.5v-9A1.5 1.5 0 0 1 4 6z", mode: "stroke" },
            { d: "M16.5 10.5l5-3v9l-5-3z", mode: "stroke" }
        ]},
        "folder": { view: 24, paths: [
            { d: "M3 6h7l2 2.5h9V19H3z", mode: "stroke" },
            { d: "M3 10h18", mode: "stroke" }
        ]},
        "locate": { view: 24, paths: [
            { d: "M12 5a7 7 0 1 1 0 14a7 7 0 1 1 0-14z", mode: "stroke" },
            { d: "M12 10a2 2 0 1 1 0 4a2 2 0 1 1 0-4z", mode: "stroke" },
            { d: "M12 2v3M12 19v3M2 12h3M19 12h3", mode: "stroke" }
        ]},
        "measure": { view: 24, paths: [
            { d: "M3.5 8h17a1 1 0 0 1 1 1v6a1 1 0 0 1-1 1h-17a1 1 0 0 1-1-1V9a1 1 0 0 1 1-1z", mode: "stroke" },
            { d: "M7 8v4M12 8v5M17 8v4", mode: "stroke" }
        ]},
        "defect": { view: 24, paths: [
            { d: "M12 3l9.5 17H2.5z", mode: "stroke" },
            { d: "M12 9v5M12 17v.2", mode: "stroke" }
        ]},
        "ocr": { view: 24, paths: [
            { d: "M4 19l5-14 5 14M6 14h6M15 19l3-9 3 9M16.2 16h3.6", mode: "stroke" }
        ]},
        "logic": { view: 24, paths: [
            { d: "M4 6h6v6h10M4 18h6v-6", mode: "stroke" },
            { d: "M20 10a2 2 0 1 1 0 4a2 2 0 1 1 0-4z", mode: "stroke" }
        ]},
        "branch": { view: 24, paths: [
            { d: "M6 4v16", mode: "stroke" },
            { d: "M6 9c4 0 5-4 9-4h3", mode: "stroke" },
            { d: "M6 15c4 0 5 4 9 4h3", mode: "stroke" }
        ]},
        "text": { view: 24, paths: [
            { d: "M5 6h14M5 12h14M5 18h9", mode: "stroke" }
        ]},
        "output": { view: 24, paths: [
            { d: "M4 4h11v16H4z", mode: "stroke" },
            { d: "M15 12h6M18 9l3 3-3 3", mode: "stroke" }
        ]},
        "first": { view: 24, paths: [
            { d: "M6 5v14", mode: "stroke", width: 2.2 },
            { d: "M19 5l-10 7 10 7z", mode: "fill" }
        ]},
        "previous": { view: 24, paths: [
            { d: "M18 5l-10 7 10 7z", mode: "fill" }
        ]},
        "next": { view: 24, paths: [
            { d: "M6 5l10 7-10 7z", mode: "fill" }
        ]},
        "last": { view: 24, paths: [
            { d: "M18 5v14", mode: "stroke", width: 2.2 },
            { d: "M5 5l10 7-10 7z", mode: "fill" }
        ]},
        "refresh": { view: 24, paths: [
            { d: "M20 11a8 8 0 1 0-2.3 6.2", mode: "stroke" },
            { d: "M20 5v6h-6", mode: "stroke" }
        ]},
        "loop": { view: 24, paths: [
            { d: "M4 9V7a3 3 0 0 1 3-3h10l-2-2M20 15v2a3 3 0 0 1-3 3H7l2 2", mode: "stroke" },
            { d: "M17 4l2 2-2 2M7 18l-2 2 2 2", mode: "stroke" }
        ]},
        "image": { view: 24, paths: [
            { d: "M3 5h18v14H3z", mode: "stroke" },
            { d: "M3 16l5-5 4 4 3-3 6 6", mode: "stroke" },
            { d: "M15.5 9a1.2 1.2 0 1 1 0 2.4 1.2 1.2 0 0 1 0-2.4z", mode: "fill" }
        ]},
        "play": { view: 24, paths: [ { d: "M7 4l13 8-13 8z", mode: "fill" } ] },
        "pause": { view: 24, paths: [
            { d: "M6 4h4v16H6z", mode: "fill" },
            { d: "M14 4h4v16h-4z", mode: "fill" }
        ]},
        "stop": { view: 24, paths: [ { d: "M5 5h14v14H5z", mode: "fill" } ] },
        "save": { view: 24, paths: [
            { d: "M4 3h13l3 3v15H4z", mode: "stroke" },
            { d: "M8 3v6h8V3M8 21v-7h8v7", mode: "stroke" }
        ]},
        "check": { view: 24, paths: [ { d: "M4 12.5l5 5L20 6.5", mode: "stroke", width: 2.4, cap: "round" } ] },
        "cross": { view: 24, paths: [ { d: "M5 5l14 14M19 5L5 19", mode: "stroke", width: 2.4, cap: "round" } ] },
        "sun": { view: 24, paths: [
            { d: "M12 8a4 4 0 1 1 0 8a4 4 0 1 1 0-8z", mode: "stroke" },
            { d: "M12 2v2M12 20v2M2 12h2M20 12h2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4", mode: "stroke" }
        ]},
        "moon": { view: 24, paths: [ { d: "M20 14.5A8.5 8.5 0 0 1 9.5 4 8.5 8.5 0 1 0 20 14.5z", mode: "stroke" } ] },
        "chevron-left": { view: 24, paths: [ { d: "M15 5l-7 7 7 7", mode: "stroke", width: 2, cap: "round" } ] },
        "chevron-right": { view: 24, paths: [ { d: "M9 5l7 7-7 7", mode: "stroke", width: 2, cap: "round" } ] },
        "search": { view: 24, paths: [
            { d: "M10 4a6 6 0 1 1 0 12a6 6 0 1 1 0-12z", mode: "stroke" },
            { d: "M14.5 14.5L20 20", mode: "stroke" }
        ]},
        "layers": { view: 24, paths: [
            { d: "M12 3l9 5-9 5-9-5 9-5z", mode: "stroke" },
            { d: "M3 12l9 5 9-5", mode: "stroke" },
            { d: "M3 16l9 5 9-5", mode: "stroke" }
        ]},
        "pan": { view: 24, paths: [
            { d: panPathHead + panPathTail, mode: "stroke" }
        ]},
        "grid": { view: 24, paths: [ { d: "M3 3h18v18H3zM9 3v18M15 3v18M3 9h18M3 15h18", mode: "stroke" } ] },
        "fit": { view: 24, paths: [ { d: "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5", mode: "stroke" } ] },
        "lock": { view: 24, paths: [
            { d: "M7 10V7a5 5 0 0 1 10 0v3", mode: "stroke" },
            { d: "M5 10h14v11H5z", mode: "stroke" }
        ]}
    })

    implicitWidth: 16
    implicitHeight: 16
    antialiasing: true
    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onStrokeWidthChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        var def = defs[name]
        if(!def)
            return
        var s = Math.min(width / def.view, height / def.view)
        ctx.save()
        ctx.scale(s, s)
        ctx.strokeStyle = color
        ctx.fillStyle = color
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        for(var i = 0; i < def.paths.length; ++i){
            var p = def.paths[i]
            ctx.beginPath()
            ctx.path = p.d
            if(p.mode === "fill"){
                ctx.fill()
            }else{
                ctx.lineWidth = p.width !== undefined ? p.width : strokeWidth
                if(p.cap === "round")
                    ctx.lineCap = "round"
                else
                    ctx.lineCap = "butt"
                ctx.stroke()
            }
        }
        ctx.restore()
    }
}
