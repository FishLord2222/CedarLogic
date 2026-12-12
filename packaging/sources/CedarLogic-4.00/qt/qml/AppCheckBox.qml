import QtQuick
import QtQuick.Controls
CheckBox {
    id:control
    spacing:8;padding:4
    indicator:Rectangle {
        x:control.leftPadding;y:(control.height-height)/2;width:18;height:18
        radius:(theme.rounded?3:0);color:control.checked?theme.accent:theme.background
        border.color:control.activeFocus?theme.accent:theme.border;border.width:control.activeFocus?2:1
        Text{anchors.centerIn:parent;text:control.checked?"✓":"";color:theme.colors["ui.accentText"];font.pixelSize:14}
    }
    contentItem:Text{text:control.text;font:control.font;color:control.enabled?theme.text:theme.muted;leftPadding:control.indicator.width+control.spacing;verticalAlignment:Text.AlignVCenter}
}
