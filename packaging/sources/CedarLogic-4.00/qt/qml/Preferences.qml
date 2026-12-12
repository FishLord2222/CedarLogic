import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Dialog {
    id: prefs
    title: "Preferences"
    modal: true; parent:Overlay.overlay; width:Math.min(850,parent.width-24); height:Math.min(700,parent.height-24)
    anchors.centerIn: parent
    standardButtons: Dialog.Apply | Dialog.Ok | Dialog.Cancel
    property bool signingRequired:false
    function openForSigning(){section=2;signingRequired=true;open();Qt.callLater(function(){signatureName.forceActiveFocus()})}
    property var draft: ({})
    property string chosenMode: "system"
    property string chosenAccent: "Teal"
    property int section: 0
    property bool loading:false
    function load() {
        loading=true
        theme.beginThemePreview()
        themeEditor.load(theme.themeDocument)
        draft = Object.assign({}, theme.editorSettings)
        chosenMode = theme.mode; chosenAccent = theme.accentName
        loading=false
    }
    function apply() {
        let applied=prefs.draft.advancedThemes
            ?theme.applyTheme(themeEditor.document,chosenMode)
            :theme.applyBasicAppearance(themeEditor.document,chosenMode)
        if(!applied)return false
        theme.apply(chosenMode,chosenAccent,draft)
        theme.beginThemePreview();themeEditor.load(theme.themeDocument)
        return true
    }
    function put(key,value) { let d=Object.assign({},draft);d[key]=value;draft=d }
    enter:Transition { NumberAnimation { property:"opacity";from:0;to:1;duration:120;easing.type:Easing.OutCubic } }
    background:Rectangle { objectName:"preferencesBackground";color:theme.panel;radius:(theme.rounded?8:0);border.color:theme.border }
    onAboutToShow: load()
    onClosed:{theme.cancelThemePreview();signingRequired=false}
    footer:ColumnLayout {
        Label{objectName:"preferencesThemeError";Layout.fillWidth:true;Layout.leftMargin:12;Layout.rightMargin:12;text:theme.themeError;visible:text.length>0;wrapMode:Text.WordWrap;color:theme.text}
        RowLayout {
            spacing:8
            Item{Layout.fillWidth:true}
            AppButton{objectName:"preferencesApply";text:"Apply";onClicked:prefs.apply()}
            AppButton{objectName:"preferencesOK";text:"OK";highlighted:true;onClicked:if(prefs.apply())prefs.close()}
            AppButton{objectName:"preferencesCancel";text:"Cancel";onClicked:prefs.close()}
            Item{Layout.preferredWidth:12}
        }
    }
    header: Label { text: "Preferences";font.pixelSize: 20;font.weight: Font.DemiBold;color:theme.text; padding: 22 }
    contentItem: RowLayout {
        spacing: 22
        ColumnLayout {
            Layout.preferredWidth: 128;Layout.fillHeight: true
            Repeater {
                model: ["Appearance","Editor","Files"]
                delegate: Button {
                    required property string modelData
                    required property int index
                    text: modelData;Layout.fillWidth:true;implicitHeight:38
                    onClicked:prefs.section=index
                    background: Rectangle { radius:(theme.rounded?5:0);color:prefs.section===index?Qt.alpha(theme.accent,0.13):parent.hovered?theme.raised:"transparent" }
                    contentItem: Label { text:parent.text;color:prefs.section===index?theme.accent:theme.text;leftPadding:12;verticalAlignment:Text.AlignVCenter }
                }
            }
            Item { Layout.fillHeight:true }
        }
        Rectangle { Layout.fillHeight:true;Layout.preferredWidth:1;color:theme.border }
        ScrollView {
            id:sections;objectName:"preferenceSections";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
            StackLayout {
            width:sections.availableWidth;height:Math.max(implicitHeight,sections.availableHeight)
            currentIndex:prefs.section
            ColumnLayout {
                spacing:16
                Label{text:"Appearance mode";color:theme.text}
                AppCombo {
                    objectName:"appearanceMode";Layout.fillWidth:true
                    model:["Follow system","Light","Dark"]
                    currentIndex:Math.max(0,["system","light","dark"].indexOf(prefs.chosenMode))
                    onActivated:prefs.chosenMode=["system","light","dark"][currentIndex]
                }
                Label{text:"Theme preset";color:theme.text;visible:!prefs.draft.advancedThemes}
                AppCombo {
                    objectName:"basicThemePreset";Layout.fillWidth:true;visible:!prefs.draft.advancedThemes
                    model:theme.themeLibrary;textRole:"name";currentIndex:themeEditor.selectedIndex()
                    displayText:currentIndex>=0?currentText:themeEditor.document.name+" (unsaved)"
                    onActivated:function(index){themeEditor.load(theme.findTheme(theme.themeLibrary[index].id));themeEditor.edited()}
                }
                RowLayout {
                    Layout.fillWidth:true
                    Label{text:"Control shape";color:theme.text;Layout.fillWidth:true}
                    AppCombo{objectName:"themeShape";model:["Rounded","Square"];currentIndex:themeEditor.document.shape==="square"?1:0;onActivated:themeEditor.modify("shape",currentIndex===1?"square":"rounded")}
                }
                AppCheckBox {
                    objectName:"advancedThemesPreference";text:"Advanced: custom themes"
                    checked:!!prefs.draft.advancedThemes
                    onToggled:prefs.put("advancedThemes",checked)
                }
                ThemeEditor{id:themeEditor;Layout.fillWidth:true;visible:!!prefs.draft.advancedThemes}
                Item { Layout.fillHeight:true }
            }
            ColumnLayout {
                spacing:12
                Label { text:"Editor";font.pixelSize:18;font.bold:true;color:theme.text }
                AppCheckBox { text:"Show gridlines";checked:!!prefs.draft.grid;onToggled:prefs.put("grid",checked) }
                AppCheckBox { objectName:"sidebarNamesPreference";text:"Show sidebar part names";checked:!!prefs.draft.sidebarNames;onToggled:prefs.put("sidebarNames",checked) }
                AppCheckBox { text:"Show wire connection points";checked:!!prefs.draft.connections;onToggled:prefs.put("connections",checked) }
                RowLayout {
                    Label { text:"Connection dot size";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox { from:5;to:100;value:Math.round((prefs.draft.connectionRadius||0.18)*100);editable:true;textFromValue:function(v){return (v/100).toFixed(2)};valueFromText:function(t){return Math.round(Number(t)*100)};onValueModified:prefs.put("connectionRadius",value/100) }
                }
                RowLayout {
                    Label { text:"Pin connection radius (pixels)";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox { objectName:"pinConnectionRadiusPreference";from:3;to:24;value:prefs.draft.pinConnectionRadius||6;editable:true;onValueModified:prefs.put("pinConnectionRadius",value) }
                }
                Label { text:"Distance from the pointer to a pin when connecting wires. Stays the same on screen as you zoom.";color:theme.muted;font.pixelSize:12;wrapMode:Text.WordWrap;Layout.fillWidth:true }
                RowLayout {
                    Label { text:"Help touchpad speed";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox {
                        objectName:"helpTouchpadSpeedPreference";from:1;to:8;editable:true
                        value:prefs.draft.helpTouchpadSpeed||3
                        textFromValue:function(v){return v+"×"}
                        valueFromText:function(t){return parseInt(t)||3}
                        onValueModified:prefs.put("helpTouchpadSpeed",value)
                    }
                }
                Label { text:"Touchpad scrolling in tutorial and help pages.";color:theme.muted;font.pixelSize:12;wrapMode:Text.WordWrap;Layout.fillWidth:true }
                RowLayout {
                    Layout.fillWidth:true
                    Label { text:"Right-click action";color:theme.text;Layout.fillWidth:true }
                    AppCombo {
                        objectName:"rightClickActionPreference";model:["Open options","Rotate"]
                        currentIndex:prefs.draft.rightClickRotate?1:0
                        onActivated:prefs.put("rightClickRotate",currentIndex===1)
                    }
                }
                Label { text:prefs.draft.rightClickRotate?"Right-click rotates components; double-click opens their options. Double-click text to edit it inline.":"Right-click opens component options. Double-click text to edit it inline.";color:theme.muted;font.pixelSize:12;wrapMode:Text.WordWrap;Layout.fillWidth:true }
                Label { text:"Use the middle mouse button to pan.\nScroll to zoom; Esc cancels placement or wiring.";color:theme.muted;font.pixelSize:12;wrapMode:Text.WordWrap;Layout.fillWidth:true }
                RowLayout {
                    Label { text:"Refresh rate (FPS)";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox { from:10;to:1000;value:prefs.draft.fps||60;editable:true;onValueModified:prefs.put("fps",value) }
                }
                RowLayout {
                    Label { text:"Step interval (ms)";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox { from:1;to:1000;value:prefs.draft.stepMs||25;editable:true;onValueModified:prefs.put("stepMs",value) }
                }
                Item { Layout.fillHeight:true }
            }
            ColumnLayout {
                spacing:16
                Label { text:"Files";font.pixelSize:18;font.bold:true;color:theme.text }
                RowLayout {
                    Label { text:"Autosave interval (minutes)";color:theme.text;Layout.fillWidth:true }
                    AppSpinBox { from:0;to:60;value:prefs.draft.autosaveMinutes===undefined?3:prefs.draft.autosaveMinutes;editable:true;onValueModified:prefs.put("autosaveMinutes",value) }
                }
                Label { text:"Set to 0 to disable autosave.";color:theme.muted;font.pixelSize:12 }
                Label { text:"Sign username";color:theme.text }
                Label { objectName:"signatureWarning";visible:prefs.signingRequired;text:"A Sign username is required before signing a circuit.";color:theme.accent;wrapMode:Text.WordWrap;Layout.fillWidth:true }
                AppField { id:signatureName;objectName:"signatureNameField";Layout.fillWidth:true;text:prefs.draft.signature||"";placeholderText:"Name shown on signed circuits";onTextEdited:prefs.put("signature",text) }
                Item { Layout.fillHeight:true }
            }
            }
        }
    }
}
