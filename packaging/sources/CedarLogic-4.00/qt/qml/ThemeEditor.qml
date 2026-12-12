import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ColumnLayout {
    id:editor
    objectName:"themeEditor"
    property var document:theme.defaultTheme()
    property string paletteMode:theme.dark?"dark":"light"
    property string group:"Interface"
    property string pickedRole:""
    property var library:theme.themeLibrary
    signal edited()
    function load(value){document=value;paletteMode=theme.dark?"dark":"light"}
    function modify(field,value) {
        let next=JSON.parse(JSON.stringify(document))
        if(next.id==="default"){next.id="";next.name="My theme"}
        next[field]=value;document=next;edited()
    }
    function setColor(key,value) {
        let next=JSON.parse(JSON.stringify(document))
        if(next.id==="default"){next.id="";next.name="My theme"}
        next.palettes[paletteMode][key]=String(value);document=next;edited()
    }
    function selectedIndex(){for(let i=0;i<library.length;i++)if(library[i].id===document.id)return i;return -1}
    function rows(){return theme.colorRoles.filter(function(role){return role.group===editor.group})}
    spacing:12
    Label{text:"Theme & colors";font.pixelSize:18;font.bold:true;color:theme.text}
    RowLayout {
        Layout.fillWidth:true
        AppCombo {
            id:presets;objectName:"themePreset";Layout.fillWidth:true;model:editor.library;textRole:"name"
            currentIndex:editor.selectedIndex()
            displayText:currentIndex>=0?currentText:editor.document.name+" (unsaved)"
            onActivated:function(index){editor.document=theme.findTheme(editor.library[index].id);editor.edited()}
        }
        AppButton{objectName:"importTheme";text:"Import…";implicitWidth:75;onClicked:{let path=backend.chooseThemeFile(false);if(path.length){let id=theme.importThemeFile(path);if(id.length){editor.document=theme.findTheme(id);editor.edited()}}}}
        AppButton{objectName:"exportTheme";text:"Export…";implicitWidth:75;onClicked:{let path=backend.chooseThemeFile(true);if(path.length)theme.exportThemeFile(editor.document,path)}}
    }
    RowLayout {
        Layout.fillWidth:true
        AppField{objectName:"themeName";Layout.fillWidth:true;text:editor.document.name;Accessible.name:"Theme name";onTextEdited:editor.modify("name",text)}
        AppButton{objectName:"saveThemeCopy";text:"Save copy";implicitWidth:90;onClicked:{let id=theme.saveTheme(editor.document,editor.document.name==="CedarLogic"?"My theme":editor.document.name,true);if(id.length){editor.document=theme.findTheme(id);editor.edited()}}}
        AppButton{objectName:"deleteTheme";text:"Delete";implicitWidth:70;enabled:editor.document.id!=="default" && String(editor.document.id).length>0;onClicked:{if(theme.deleteTheme(editor.document.id)){editor.document=theme.defaultTheme();editor.edited()}}}
    }
    Label{text:"Edit palette";font.bold:true;color:theme.text}
    RowLayout {
        AppButton{objectName:"editLightPalette";text:"☀  Light";highlighted:editor.paletteMode==="light";onClicked:editor.paletteMode="light"}
        AppButton{objectName:"editDarkPalette";text:"☾  Dark";highlighted:editor.paletteMode==="dark";onClicked:editor.paletteMode="dark"}
        Label{text:"Changes take effect with Apply or OK.";Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.muted;font.pixelSize:11}
    }
    Flow {
        Layout.fillWidth:true;Layout.preferredHeight:childrenRect.height;spacing:6
        Repeater{
            model:["Interface","Canvas","Signals","Oscilloscope"]
            delegate:AppButton{required property string modelData;text:modelData;implicitWidth:110;highlighted:editor.group===modelData;onClicked:editor.group=modelData}
        }
    }
    Repeater {
        model:editor.rows()
        delegate:RowLayout {
            required property var modelData
            Layout.fillWidth:true;spacing:10
            Label{text:parent.modelData.label;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.text}
            Button {
                id:colorButton
                objectName:"themeColor_"+parent.modelData.key
                property string roleKey:parent.modelData.key
                Accessible.name:parent.modelData.label+" color"
                implicitWidth:135;implicitHeight:32
                onClicked:{editor.pickedRole=roleKey;picker.openFor(parent.modelData.label,editor.document.palettes[editor.paletteMode][roleKey],parent.modelData.alpha)}
                contentItem:RowLayout{
                    Rectangle{width:22;height:22;radius:(theme.rounded?4:0);color:editor.document.palettes[editor.paletteMode][colorButton.roleKey];border.color:theme.border}
                    Label{text:editor.document.palettes[editor.paletteMode][colorButton.roleKey];color:theme.text;font.family:"monospace";font.pixelSize:11;Layout.fillWidth:true}
                }
                background:Rectangle{color:colorButton.hovered?theme.raised:theme.background;radius:(theme.rounded?5:0);border.color:colorButton.activeFocus?theme.accent:theme.border}
            }
            AppButton{text:"Reset";implicitWidth:60;onClicked:editor.setColor(parent.modelData.key,theme.defaultTheme().palettes[editor.paletteMode][parent.modelData.key])}
        }
    }
    Label {
        Layout.fillWidth:true;wrapMode:Text.WordWrap;font.pixelSize:12
        readonly property real ratio:theme.contrast(editor.document.palettes[editor.paletteMode]["ui.text"],editor.document.palettes[editor.paletteMode]["ui.panel"])
        text:"Main text contrast: "+ratio.toFixed(1)+":1"+(ratio<4.5?" — low contrast; consider more distinct text and panel colors.":"")
        color:theme.muted
    }
    Label{Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.muted;font.pixelSize:11;text:"Apply saves this theme and library changes. Cancel restores the previous appearance. Black-and-white printing stays unchanged."}
    Label{objectName:"themeError";text:theme.themeError;visible:text.length>0;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.text}
    ColorPicker{id:picker;onChosen:function(value){editor.setColor(editor.pickedRole,value)}}
}
