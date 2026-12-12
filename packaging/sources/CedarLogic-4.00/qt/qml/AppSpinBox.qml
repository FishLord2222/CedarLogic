import QtQuick
import QtQuick.Controls
SpinBox {
    id:control
    implicitHeight:34;implicitWidth:110;leftPadding:26;rightPadding:26
    background:Rectangle{color:theme.background;border.color:control.activeFocus?theme.accent:theme.border;radius:(theme.rounded?5:0)}
    contentItem:TextInput {
        text:control.textFromValue(control.value,control.locale);font:control.font;color:theme.text
        horizontalAlignment:TextInput.AlignHCenter;verticalAlignment:TextInput.AlignVCenter
        readOnly:!control.editable;validator:control.validator;selectByMouse:true
        selectionColor:theme.accent;selectedTextColor:theme.colors["ui.accentText"]
        inputMethodHints:Qt.ImhFormattedNumbersOnly
    }
    up.indicator:Rectangle {
        x:control.width-width;y:1;width:25;height:control.height-2;color:control.up.pressed?theme.raised:"transparent";radius:(theme.rounded?4:0)
        Text{anchors.centerIn:parent;text:"+";color:theme.text;font.pixelSize:16}
    }
    down.indicator:Rectangle {
        x:1;y:1;width:25;height:control.height-2;color:control.down.pressed?theme.raised:"transparent";radius:(theme.rounded?4:0)
        Text{anchors.centerIn:parent;text:"−";color:theme.text;font.pixelSize:16}
    }
}
