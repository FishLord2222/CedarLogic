import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Dialog {
    id: guide
    objectName:"tutorialDialog"
    parent:Overlay.overlay;anchors.centerIn:parent;modal:true
    title:"CedarLogic "+releaseVersion+" — Tutorial"
    width:Math.min(960,parent.width-24);height:Math.min(660,parent.height-24)
    standardButtons:Dialog.Close
    property var topics:backend.helpTopics()
    property var indexEntries:backend.helpIndex()
    property var searchResults:[]
    property string extraFile:""
    property string extraTitle:""
    readonly property string selectedFile:extraFile.length?extraFile:(topics[topicIndex]?topics[topicIndex].file:"")
    readonly property string topicHtml:selectedFile.length?backend.helpText(selectedFile):""
    property int topicIndex:0
    property var expanded:({})
    readonly property real touchpadScrollSpeed:Math.max(1,Math.min(8,Number(theme.editorSettings.helpTouchpadSpeed)||3))
    function fitImages(html, available) {
        // The selected topic's title is already displayed above the scroll view.
        html=html.replace(/^\s*<h1\b[^>]*>[\s\S]*?<\/h1>\s*/i, function(heading) {
            return /<img\b/i.test(heading) ? heading : ""
        })
        html=html.replace(/icons\/([a-z-]+)-light\.png/g, function(match,name) {
            return "icons/"+name+(theme.dark?"-dark.png":"-light.png")
        })
        // Keep the capture's aspect ratio on smaller windows and at high DPI.
        return html.replace(/width="(\d+)" height="(\d+)"/g, function(match,w,h) {
            let width=Math.max(1,Math.min(Number(w),Math.floor(available)))
            return 'width="'+width+'" height="'+Math.round(Number(h)*width/Number(w))+'"'
        })
    }
    function selectTopic(index) {
        if(index<0 || index>=topics.length || topics[index].category)return
        extraFile="";extraTitle="";topicIndex=index
        let parents=Object.assign({},expanded)
        let depth=topics[index].depth
        for(let i=index-1;i>=0;i--)if(topics[i].depth<depth){parents[i]=true;depth=topics[i].depth}
        expanded=parents
        page.contentItem.contentY=0
    }
    function openFile(file,title) {
        for(let i=0;i<topics.length;i++)if(topics[i].file===file){selectTopic(i);return}
        extraFile=file;extraTitle=title;topicIndex=-1;page.contentItem.contentY=0
    }
    function filteredIndex(query) {
        let text=query.trim().toLowerCase()
        return indexEntries.filter(function(entry){return !text.length||entry.title.toLowerCase().indexOf(text)>=0})
    }
    function searchNow() {searchResults=backend.helpSearch(searchQuery.text)}
    Timer {id:searchDelay;interval:160;onTriggered:guide.searchNow()}
    Shortcut {sequence:"Ctrl+F";enabled:guide.visible;onActivated:{navigation.currentIndex=2;searchQuery.forceActiveFocus();searchQuery.selectAll()}}
    function toggleCategory(index) {
        let next=Object.assign({},expanded)
        next[index]=!next[index]
        expanded=next
    }
    function visibleTopics() {
        let rows=[],hiddenDepth=-1
        for(let i=0;i<topics.length;i++) {
            let entry=topics[i]
            if(hiddenDepth>=0 && entry.depth>hiddenDepth)continue
            hiddenDepth=-1
            rows.push(Object.assign({sourceIndex:i},entry))
            if(entry.category && !expanded[i])hiddenDepth=entry.depth
        }
        return rows
    }
    Component.onCompleted: {
        for(let i=0;i<topics.length;i++)if(topics[i].file==="Introduction.htm"){selectTopic(i);return}
    }
    background:Rectangle { color:theme.panel;radius:(theme.rounded?8:0);border.color:theme.border }
    contentItem:RowLayout {
        spacing:16
        ColumnLayout {
            Layout.preferredWidth:250;Layout.minimumWidth:180;Layout.fillHeight:true
            TabBar {
                id:navigation;objectName:"helpNavigationTabs";Layout.fillWidth:true
                background:Rectangle{color:"transparent"}
                Repeater {
                    model:["Contents","Index","Search"]
                    TabButton {
                        required property string modelData
                        required property int index
                        objectName:["tutorialContentsTab","tutorialIndexTab","tutorialSearchTab"][index]
                        implicitWidth:75;text:modelData
                        background:Rectangle{color:parent.checked?theme.raised:"transparent";radius:theme.radius(4)}
                        contentItem:Label{text:parent.text;color:parent.checked?theme.accent:theme.text;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;font.pixelSize:12}
                    }
                }
            }
            StackLayout {
                currentIndex:navigation.currentIndex;Layout.fillWidth:true;Layout.fillHeight:true
            ListView {
                id:contents;objectName:"tutorialTopics"
                Layout.fillWidth:true;Layout.fillHeight:true;clip:true
                model:guide.visibleTopics()
                ScrollBar.vertical:ScrollBar {}
                delegate:ItemDelegate {
                    id:entry
                    required property var modelData
                    required property int index
                    objectName:"tutorialEntry"+modelData.sourceIndex
                    width:contents.width;height:32
                    text:modelData.title
                    highlighted:!modelData.category && guide.topicIndex===modelData.sourceIndex
                    onClicked: {
                        contents.currentIndex=index
                        if(modelData.category)guide.toggleCategory(modelData.sourceIndex)
                        else guide.selectTopic(modelData.sourceIndex)
                    }
                    background:Rectangle { radius:(theme.rounded?4:0);color:entry.highlighted?Qt.alpha(theme.accent,0.15):entry.hovered?theme.raised:"transparent" }
                    contentItem:RowLayout {
                        spacing:5
                        Item { Layout.preferredWidth:entry.modelData.depth*12 }
                        Label { Layout.preferredWidth:12;text:entry.modelData.category?(guide.expanded[entry.modelData.sourceIndex]?"⌄":"›"):"";color:theme.muted }
                        Label { Layout.fillWidth:true;text:entry.text;elide:Text.ElideRight;color:entry.highlighted?theme.accent:theme.text;font.bold:entry.modelData.category;font.pixelSize:12 }
                    }
                    ToolTip.visible:hovered;ToolTip.text:text
                }
                Keys.onReturnPressed: {
                    let entry=model[currentIndex]
                    if(!entry)return
                    if(entry.category)guide.toggleCategory(entry.sourceIndex)
                    else guide.selectTopic(entry.sourceIndex)
                }
            }
            ColumnLayout {
                AppField {id:indexQuery;objectName:"tutorialIndexFilter";Layout.fillWidth:true;placeholderText:"Find an index entry";onAccepted:{if(indexList.count){let row=indexList.model[0];guide.openFile(row.file,row.title)}}}
                ListView {
                    id:indexList;objectName:"tutorialIndexEntries";Layout.fillWidth:true;Layout.fillHeight:true;clip:true
                    model:guide.filteredIndex(indexQuery.text);ScrollBar.vertical:ScrollBar{}
                    delegate:ItemDelegate {
                        required property var modelData
                        width:indexList.width;text:modelData.title;highlighted:guide.selectedFile===modelData.file
                        onClicked:guide.openFile(modelData.file,modelData.title)
                        contentItem:Label{text:parent.text;textFormat:Text.PlainText;color:parent.highlighted?theme.accent:theme.text;elide:Text.ElideRight;font.pixelSize:12}
                        background:Rectangle{color:parent.highlighted?Qt.alpha(theme.accent,.15):parent.hovered?theme.raised:"transparent";radius:theme.radius(4)}
                        ToolTip.visible:hovered;ToolTip.text:text
                    }
                    Keys.onReturnPressed:{if(currentIndex>=0&&currentIndex<model.length){let row=model[currentIndex];guide.openFile(row.file,row.title)}}
                }
            }
            ColumnLayout {
                AppField {id:searchQuery;objectName:"tutorialSearchField";Layout.fillWidth:true;placeholderText:"Search tutorial text";onTextEdited:searchDelay.restart();onAccepted:{searchDelay.stop();guide.searchNow();if(guide.searchResults.length){let row=guide.searchResults[0];guide.openFile(row.file,row.title)}}}
                Label {objectName:"tutorialSearchStatus";Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.muted;font.pixelSize:11;text:searchQuery.text.trim().length?guide.searchResults.length+" matching pages":"Search page titles, index entries and tutorial text."}
                ListView {
                    id:results;objectName:"tutorialSearchResults";Layout.fillWidth:true;Layout.fillHeight:true;clip:true
                    model:guide.searchResults;ScrollBar.vertical:ScrollBar{}
                    delegate:ItemDelegate {
                        required property var modelData
                        width:results.width;height:86;highlighted:guide.selectedFile===modelData.file
                        onClicked:guide.openFile(modelData.file,modelData.title)
                        contentItem:ColumnLayout {
                            spacing:3
                            Label {Layout.fillWidth:true;text:parent.parent.modelData.title;textFormat:Text.PlainText;color:theme.accent;font.pixelSize:12;font.bold:true;elide:Text.ElideRight}
                            Label {Layout.fillWidth:true;Layout.fillHeight:true;text:parent.parent.modelData.snippet;textFormat:Text.PlainText;color:theme.text;font.pixelSize:11;wrapMode:Text.WordWrap;maximumLineCount:3;elide:Text.ElideRight}
                        }
                        background:Rectangle{color:parent.highlighted?Qt.alpha(theme.accent,.15):parent.hovered?theme.raised:"transparent";radius:theme.radius(4)}
                    }
                    Keys.onReturnPressed:{if(currentIndex>=0&&currentIndex<model.length){let row=model[currentIndex];guide.openFile(row.file,row.title)}}
                }
            }
            }
        }
        Rectangle { Layout.preferredWidth:1;Layout.fillHeight:true;color:theme.border }
        ColumnLayout {
            Layout.fillWidth:true;Layout.fillHeight:true
            Label { text:guide.extraTitle.length?guide.extraTitle:(guide.topics[guide.topicIndex] ? guide.topics[guide.topicIndex].title : "Tutorial");color:theme.text;font.pixelSize:18;font.bold:true;Layout.fillWidth:true;elide:Text.ElideRight }
            ScrollView {
                id:page;objectName:"tutorialPage";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
                WheelHandler {
                    parent:page.contentItem;target:null
                    acceptedDevices:PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel:function(event) {
                        // Wayland may identify a phased pixel gesture as a mouse event.
                        let gesture=event.device.type===PointerDevice.TouchPad
                            || (event.phase!==Qt.NoScrollPhase && event.pixelDelta.y!==0)
                            || (event.angleDelta.y===0 && event.pixelDelta.y!==0)
                        let delta=gesture
                            ? (event.pixelDelta.y!==0?event.pixelDelta.y:event.angleDelta.y)*guide.touchpadScrollSpeed
                            : event.angleDelta.y
                        if(delta===0) {
                            event.accepted=false
                            return
                        }
                        let view=page.contentItem
                        view.cancelFlick()
                        let top=view.originY
                        let bottom=top+Math.max(0,view.contentHeight-view.height)
                        // Apply each packet once; momentum and natural direction are supplied by Qt.
                        view.contentY=Math.max(top,Math.min(bottom,view.contentY-delta))
                        event.accepted=true
                    }
                }
                Text {
                    objectName:"tutorialText";width:page.availableWidth
                    text:guide.fitImages(guide.topicHtml,width)
                    baseUrl:backend.helpBaseUrl();textFormat:Text.RichText;wrapMode:Text.WordWrap
                    color:theme.text;font.pixelSize:14
                    onLinkActivated:function(link){
                        let name=link.substring(link.lastIndexOf("/")+1).split("#")[0]
                        if(/\.htm$/i.test(name))guide.openFile(name,name.replace(/_/g," ").replace(/\.htm$/i,""))
                    }
                }
            }
        }
    }
}
