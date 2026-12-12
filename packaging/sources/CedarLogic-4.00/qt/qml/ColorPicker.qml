import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Popup {
    id:picker
    objectName:"themeColorPicker"
    parent:Overlay.overlay;modal:true;focus:true
    width:Math.min(350,parent.width-24);height:Math.min(alphaAllowed?510:455,parent.height-24)
    anchors.centerIn:parent;closePolicy:Popup.CloseOnEscape | Popup.CloseOnPressOutside
    property color selectedColor:"#ff0000"
    property bool alphaAllowed:false
    property real hue:0
    property real saturation:1
    property real brightness:1
    property real opacityValue:1
    property string roleLabel:"Color"
    signal chosen(color value)
    function setColor(c) {
        selectedColor=c;c=selectedColor
        if(c.hsvHue>=0)hue=c.hsvHue
        saturation=c.hsvSaturation;brightness=c.hsvValue;opacityValue=alphaAllowed?c.a:1
        hex.text=String(selectedColor)
    }
    function updateColor(){selectedColor=Qt.hsva(hue,saturation,brightness,opacityValue);hex.text=String(selectedColor)}
    function edit(c){setColor(c)}
    function openFor(label,value,alpha){roleLabel=label;alphaAllowed=alpha;setColor(value);open()}
    background:Rectangle{color:theme.panel;border.color:theme.border;radius:(theme.rounded?8:0)}
    contentItem:ColumnLayout {
        spacing:10
        Label{text:picker.roleLabel;font.bold:true;color:theme.text;Layout.fillWidth:true;elide:Text.ElideRight}
        RowLayout {
            spacing:7
            Repeater {
                model:["#6fa8ed","#77c38b","#ffd64f","#ff9942","#f56565","#ec8eb7","#706ada","#777777","#ffffff"]
                delegate:AbstractButton {
                    required property string modelData
                    implicitWidth:25;implicitHeight:25;Accessible.name:"Swatch "+modelData
                    onClicked:picker.edit(modelData)
                    background:Rectangle{radius:width/2;color:parent.modelData;border.color:parent.activeFocus?theme.accent:theme.border;border.width:parent.activeFocus?2:1}
                }
            }
        }
        RowLayout {
            Layout.fillWidth:true;Layout.preferredHeight:185;spacing:10
            Rectangle {
                id:square;objectName:"colorSaturationBrightness";Layout.fillWidth:true;Layout.fillHeight:true
                color:Qt.hsva(picker.hue,1,1,1);Accessible.name:"Saturation and brightness"
                Rectangle{anchors.fill:parent;rotation:0;gradient:Gradient{orientation:Gradient.Horizontal;GradientStop{position:0;color:"white"}GradientStop{position:1;color:"transparent"}}}
                Rectangle{anchors.fill:parent;gradient:Gradient{GradientStop{position:0;color:"transparent"}GradientStop{position:1;color:"black"}}}
                Rectangle{x:picker.saturation*(parent.width-1)-5;y:(1-picker.brightness)*(parent.height-1)-5;width:10;height:10;radius:5;color:"transparent";border.color:"white";border.width:2}
                MouseArea{anchors.fill:parent;onPressed:function(mouse){set(mouse)};onPositionChanged:function(mouse){if(pressed)set(mouse)}
                    function set(mouse){picker.saturation=Math.max(0,Math.min(1,mouse.x/width));picker.brightness=1-Math.max(0,Math.min(1,mouse.y/height));picker.updateColor()}}
            }
            Slider {
                id:hueSlider;objectName:"colorHue";orientation:Qt.Vertical;Layout.fillHeight:true;Layout.preferredWidth:28;from:0;to:1;value:picker.hue
                Accessible.name:"Hue";onMoved:{picker.hue=Math.min(.99999,value);picker.updateColor()}
                background:Rectangle{width:16;height:parent.availableHeight;x:(parent.width-width)/2;y:parent.topPadding;gradient:Gradient{
                    GradientStop{position:0;color:"red"}GradientStop{position:.1667;color:"magenta"}GradientStop{position:.3333;color:"blue"}GradientStop{position:.5;color:"cyan"}GradientStop{position:.6667;color:"lime"}GradientStop{position:.8333;color:"yellow"}GradientStop{position:1;color:"red"}}}
                handle:Rectangle{x:1;y:hueSlider.topPadding+hueSlider.visualPosition*(hueSlider.availableHeight-height);width:26;height:7;color:"transparent";border.color:theme.text;border.width:2;radius:(theme.rounded?2:0)}
            }
        }
        Label{text:picker.alphaAllowed?"HEX — #RRGGBB or #AARRGGBB":"HEX — #RRGGBB";color:theme.muted;font.pixelSize:11}
        RowLayout {
            Layout.fillWidth:true
            AppField {
                id:hex;objectName:"themeHexColor";Layout.fillWidth:true
                text:String(picker.selectedColor);Accessible.name:picker.alphaAllowed?"HEX color, #RRGGBB or #AARRGGBB":"HEX color, #RRGGBB"
                onEditingFinished:if(theme.validColor(text,picker.alphaAllowed))picker.setColor(text)
            }
            Rectangle{width:30;height:30;color:picker.selectedColor;border.color:theme.border;radius:(theme.rounded?4:0)}
        }
        RowLayout {
            Layout.fillWidth:true;spacing:6
            Repeater {
                model:["R","G","B"]
                delegate:ColumnLayout {
                    required property string modelData
                    required property int index
                    Layout.fillWidth:true;spacing:2
                    Label{text:parent.modelData;color:theme.muted}
                    AppSpinBox {
                        Layout.fillWidth:true;implicitWidth:80;from:0;to:255;editable:true
                        Accessible.name:parent.modelData+" channel"
                        value:Math.round([picker.selectedColor.r,picker.selectedColor.g,picker.selectedColor.b][parent.index]*255)
                        onValueModified:{let rgb=[picker.selectedColor.r,picker.selectedColor.g,picker.selectedColor.b];rgb[parent.index]=value/255;picker.edit(Qt.rgba(rgb[0],rgb[1],rgb[2],picker.opacityValue))}
                    }
                }
            }
        }
        RowLayout {
            visible:picker.alphaAllowed;Layout.fillWidth:true
            Label{text:"Opacity";color:theme.text}
            Slider{Layout.fillWidth:true;from:0;to:1;value:picker.opacityValue;Accessible.name:"Opacity";onMoved:{picker.opacityValue=value;picker.updateColor()}}
            Label{text:Math.round(picker.opacityValue*100)+"%";color:theme.muted}
        }
        RowLayout {
            Layout.alignment:Qt.AlignRight
            AppButton{text:"Cancel";onClicked:picker.close()}
            AppButton{objectName:"applyThemeColor";text:"Use color";highlighted:true;enabled:theme.validColor(hex.text,picker.alphaAllowed);onClicked:{picker.setColor(hex.text);picker.chosen(picker.selectedColor);picker.close()}}
        }
    }
}
