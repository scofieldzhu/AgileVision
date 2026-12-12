import QtQuick

// 共享文本：field 为字段标签，section 为分区眉标，hint 为辅助说明。
Text {
    id: label
    property string variant: "field"    // field | section | hint

    color: variant === "section" ? Theme.brandInk : (variant === "hint" ? Theme.fgFaint : Theme.fgMuted)
    font.family: variant === "hint" ? Theme.fontMono : Theme.fontUi
    font.pixelSize: variant === "section" ? Theme.fs2xs : (variant === "hint" ? Theme.fs2xs : Theme.fsXs)
    font.weight: variant === "field" ? Font.DemiBold : Font.Normal
    font.letterSpacing: variant === "section" ? 0.6 : 0
    elide: Text.ElideRight
    verticalAlignment: Text.AlignVCenter
}
