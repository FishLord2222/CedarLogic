#include "CharacterRomEditor.h"
#include "Editor.h"
#include "DesktopDialogs.h"
#include "render/SegmentGeometry.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cmath>
namespace {
const QPainterPath& segmentPath(int index){
 // The glyph shape never changes. Sharing paths also makes every sample
 // preview and hit test use exactly the same retained segment outlines.
 static const std::array<QPainterPath,17> paths=[] {
  std::array<QPainterPath,17> result;
  for(int i=0;i<16;++i){const auto& polygon=cl::render::segments::sixteen()[i];auto& path=result[i];path.moveTo(polygon[0].x,polygon[0].y);for(size_t j=1;j<polygon.size();++j)path.lineTo(polygon[j].x,polygon[j].y);path.closeSubpath();}
  result[16].addEllipse(QPointF(2.1,-3.7),.17,.17);return result;
 }();return paths[index];
}
QString codeLabel(int code){
 QString name;
 if(code==32)name="Space";
 else if(code==127)name="DEL";
 else if(code<32)name="Control";
 else if(code>=128)name="Custom";
 else name=QString(QChar(code));
 return QString("%1  ·  0x%2  %3").arg(code,3).arg(code,2,16,QChar('0')).arg(name);
}
}
GlyphCanvas::GlyphCanvas(QWidget* parent):QWidget(parent){setMinimumSize(35,66);}
QTransform GlyphCanvas::transform() const{
 const double scale=std::min(width()/5.4,height()/8.6);QTransform t;t.translate(width()/2.0,height()/2.0);t.scale(scale,-scale);return t;
}
QPointF GlyphCanvas::segmentCenter(int index)const{return transform().map(segmentPath(index).boundingRect().center());}
void GlyphCanvas::paintEvent(QPaintEvent*){
 QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),palette().color(QPalette::Base));p.setTransform(transform());p.setPen(Qt::NoPen);
 const QColor on=palette().color(QPalette::Highlight),bg=palette().color(QPalette::Base);
 const QColor off=QColor::fromRgbF(bg.redF()*.84+on.redF()*.16,bg.greenF()*.84+on.greenF()*.16,bg.blueF()*.84+on.blueF()*.16);
 for(int i=0;i<17;++i){p.setBrush(bits&(1u<<i)?on:off);p.drawPath(segmentPath(i));}
}
void GlyphCanvas::mousePressEvent(QMouseEvent* event){
 if(event->button()!=Qt::LeftButton || !changed)return;
 const auto point=transform().inverted().map(event->position());
 for(int i=0;i<17;++i)if(segmentPath(i).contains(point)){changed(bits^(1u<<i));event->accept();return;}
}
QByteArray characterFontJson(const cl::glyph::Font& font){
 QJsonArray order,glyphs;for(auto n:cl::glyph::names())order.append(n);for(auto value:font)glyphs.append(int(value));
 return QJsonDocument(QJsonObject{{"format","cedarlogic-character-font"},{"version",1},{"segment_order",order},{"glyphs",glyphs}}).toJson();
}
bool readCharacterFont(const QByteArray& bytes,cl::glyph::Font& result,QString& error){
 auto fail=[&](const char* text){error=text;return false;};
 if(bytes.size()>128*1024)return fail("Font file is too large.");
 QJsonParseError parse;const auto doc=QJsonDocument::fromJson(bytes,&parse);const auto o=doc.object();
 if(parse.error!=QJsonParseError::NoError || !doc.isObject() || o["format"]!="cedarlogic-character-font" || o["version"].toDouble(-1)!=1)return fail("This is not a supported CedarLogic character font.");
 const auto order=o["segment_order"].toArray(),glyphs=o["glyphs"].toArray();
 if(order.size()!=17 || glyphs.size()!=256)return fail("A font needs 17 segment names and 256 glyphs.");
 for(int i=0;i<17;++i)if(order[i].toString()!=cl::glyph::names()[i])return fail("Segment order does not match this display.");
 cl::glyph::Font parsed{};
 for(int i=0;i<256;++i){const double n=glyphs[i].toDouble(-1);if(!glyphs[i].isDouble() || n<0 || n>cl::glyph::maximum || std::floor(n)!=n)return fail("Glyph masks must be integers between 0 and 131071.");parsed[i]=uint32_t(n);}
 result=parsed;error.clear();return true;
}
CharacterRomEditor::CharacterRomEditor(const cl::glyph::Font& font,bool low,bool bus,std::function<QString(const cl::glyph::Font&,bool,bool)> apply):draft(font),inputBus(bus),applyChanges(std::move(apply)){
 setObjectName("characterRomDialog");setWindowTitle("Character ROM — Glyph editor");resize(980,720);setMinimumSize(850,650);
 auto layout=new QVBoxLayout(this);auto intro=new QLabel("Choose a character code, then click segments to draw its glyph. Changes take effect when you click Apply or OK.");intro->setWordWrap(true);layout->addWidget(intro);
 auto columns=new QHBoxLayout;layout->addLayout(columns,1);
 codes=new QListWidget;codes->setObjectName("glyphCodes");codes->setMinimumWidth(190);codes->setMaximumWidth(245);
 for(int i=0;i<256;++i)codes->addItem(codeLabel(i));columns->addWidget(codes);
 auto right=new QVBoxLayout;columns->addLayout(right,1);
 auto fields=new QHBoxLayout;right->addLayout(fields);
 fields->addWidget(new QLabel("Code"));codeBox=new QSpinBox;codeBox->setObjectName("glyphCode");codeBox->setRange(0,255);fields->addWidget(codeBox);
 fields->addWidget(new QLabel("Character"));character=new QLineEdit;character->setObjectName("glyphCharacter");character->setMaxLength(1);character->setMaximumWidth(60);fields->addWidget(character);
 fields->addWidget(new QLabel("Mask (hex)"));hex=new QLineEdit;hex->setObjectName("glyphMask");hex->setMaxLength(5);hex->setMaximumWidth(100);fields->addWidget(hex);fields->addStretch();
 auto drawing=new QHBoxLayout;right->addLayout(drawing,1);
 canvas=new GlyphCanvas;canvas->setObjectName("glyphCanvas");canvas->setMinimumSize(215,335);canvas->setToolTip("Click a segment to toggle it");drawing->addWidget(canvas,1);
 auto toggles=new QGridLayout;drawing->addLayout(toggles);
 for(int i=0;i<17;++i){segments[i]=new QCheckBox(cl::glyph::names()[i]);segments[i]->setObjectName("glyphSegment"+QString::number(i));toggles->addWidget(segments[i],i%9,i/9);connect(segments[i],&QCheckBox::toggled,this,[this,i](bool on){if(!syncing)setGlyph(on?draft[code]|(1u<<i):draft[code]&~(1u<<i));});}
 canvas->changed=[this](uint32_t mask){setGlyph(mask);};
 auto actions=new QHBoxLayout;right->addLayout(actions);
 auto action=[&](const QString& text,auto fn){auto button=new QPushButton(text);actions->addWidget(button);connect(button,&QPushButton::clicked,this,fn);return button;};
 action("Clear",[this]{setGlyph(0);});action("All",[this]{setGlyph(cl::glyph::maximum);});action("Invert",[this]{setGlyph(draft[code]^cl::glyph::maximum);});action("Restore character",[this]{setGlyph(cl::glyph::defaults()[code]);});
 auto sampleRow=new QHBoxLayout;right->addLayout(sampleRow);sampleRow->addWidget(new QLabel("Preview"));sample=new QLineEdit("READY 0123");sample->setObjectName("glyphSample");sample->setMaxLength(12);sampleRow->addWidget(sample);
 auto strip=new QHBoxLayout;strip->setSpacing(3);right->addLayout(strip);
 for(auto& item:preview){item=new GlyphCanvas;item->setFixedHeight(88);strip->addWidget(item);}
 auto mode=new QHBoxLayout;layout->addLayout(mode);mode->addWidget(new QLabel("Output polarity"));polarity=new QComboBox;polarity->setObjectName("glyphPolarity");polarity->addItems({"Active high","Active low"});polarity->setCurrentIndex(low?1:0);mode->addWidget(polarity);mode->addWidget(new QLabel("Match the display's active level. Font files work with either mode."));mode->addStretch();
 message=new QLabel("CHAR: 8-bit character code → SEG: 16-bit segment bus + DP: decimal point");message->setObjectName("glyphMessage");message->setWordWrap(true);layout->addWidget(message);
 auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Apply|QDialogButtonBox::Cancel);layout->addWidget(buttons);
 auto load=buttons->addButton("Import font…",QDialogButtonBox::ActionRole);load->setObjectName("glyphImport");auto save=buttons->addButton("Export font…",QDialogButtonBox::ActionRole);save->setObjectName("glyphExport");auto restore=buttons->addButton("Restore alphabet",QDialogButtonBox::ResetRole);
 connect(load,&QPushButton::clicked,this,[this]{auto path=QFileDialog::getOpenFileName(this,"Import character font",{},"CedarLogic fonts (*.cedarfont.json);;JSON files (*.json)");if(path.isEmpty())return;QFile f(path);QString error;cl::glyph::Font parsed;if(!f.open(QIODevice::ReadOnly)){message->setText(f.errorString());return;}if(!readCharacterFont(f.read(128*1024+1),parsed,error)){message->setText(error);return;}draft=parsed;refresh(true);message->setText("Font imported into the editor. Click Apply or OK to use it in this ROM.");});
 connect(save,&QPushButton::clicked,this,[this]{if(!finishHex())return;auto path=QFileDialog::getSaveFileName(this,"Export character font","Custom.cedarfont.json","CedarLogic fonts (*.cedarfont.json)");if(path.isEmpty())return;if(!path.endsWith(".json",Qt::CaseInsensitive))path+=".cedarfont.json";QSaveFile f(path);auto data=characterFontJson(draft);if(!f.open(QIODevice::WriteOnly)||f.write(data)!=data.size()||!f.commit())message->setText("Could not save the font: "+f.errorString());else message->setText("Font exported.");});
 connect(restore,&QPushButton::clicked,this,[this]{draft=cl::glyph::defaults();refresh(true);message->setText("Default alphabet restored in the editor. Click Apply or OK to use it.");});
 connect(buttons,&QDialogButtonBox::accepted,this,[this]{if(commit())accept();});connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);connect(buttons->button(QDialogButtonBox::Apply),&QPushButton::clicked,this,[this]{commit();});
 connect(codes,&QListWidget::currentRowChanged,this,[this](int n){if(!syncing&&n>=0)selectCode(n);});connect(codeBox,qOverload<int>(&QSpinBox::valueChanged),this,[this](int n){if(!syncing)selectCode(n);});
 connect(character,&QLineEdit::textEdited,this,[this](const QString& text){if(text.isEmpty())return;if(text[0].unicode()>255){message->setText("Choose a code from 0 to 255. This ROM uses single-byte character codes.");return;}selectCode(text[0].unicode());});
 connect(hex,&QLineEdit::editingFinished,this,[this]{finishHex();});connect(sample,&QLineEdit::textChanged,this,[this]{refresh();});refresh(true);
}
void CharacterRomEditor::selectCode(int value){if(!finishHex()){refresh();return;}code=value;refresh();}
void CharacterRomEditor::setGlyph(uint32_t mask){draft[code]=mask&cl::glyph::maximum;refresh();}
bool CharacterRomEditor::finishHex(){
 bool ok=false;const auto value=hex->text().toUInt(&ok,16);
 if(!ok||value>cl::glyph::maximum){message->setText("Enter a hexadecimal mask from 00000 to 1FFFF.");return false;}
 if(draft[code]!=value)setGlyph(value);return true;
}
void CharacterRomEditor::refresh(bool allCodes){
 syncing=true;codeBox->setValue(code);codes->setCurrentRow(code);character->setText(code>=32&&code!=127?QString(QChar(code)):QString());hex->setText(QString::number(draft[code],16).toUpper().rightJustified(5,'0'));canvas->setMask(draft[code]);
 for(int i=0;i<17;++i)segments[i]->setChecked(draft[code]&(1u<<i));
 const auto builtin=cl::glyph::defaults();
 if(allCodes){for(int i=0;i<256;++i)codes->item(i)->setText(codeLabel(i)+(draft[i]!=builtin[i]?" *":""));}
 else codes->item(code)->setText(codeLabel(code)+(draft[code]!=builtin[code]?" *":""));
 auto text=sample->text();for(int i=0;i<12;++i){preview[i]->setVisible(i<text.size());preview[i]->setMask(i<text.size()&&text[i].unicode()<256?draft[text[i].unicode()]:0);}
 syncing=false;
}
bool CharacterRomEditor::commit(){if(!finishHex())return false;const auto error=applyChanges(draft,polarity->currentIndex()==1,inputBus);if(!error.isEmpty()){message->setText(error);return false;}message->setText("Character ROM updated.");return true;}

bool Editor::characterRomDialog(){
 if(selected.size()!=1)return false;const auto key=*selected.begin();
 auto exists=[this,key]{for(const auto& g:file.pages[pageIndex].gates)if(QString::fromStdString(g.uuid)==key)return g.libName=="GM_CHARACTER_ROM";return false;};
 if(!exists())return false;
 if(auto existing=memoryDialogs.value(key)){existing->show();existing->raise();existing->activateWindow();return true;}
 cl::glyph::Font font=cl::glyph::defaults();bool low=false,bus=true;
 for(const auto& g:file.pages[pageIndex].gates)if(QString::fromStdString(g.uuid)==key){bus=gatePinLayout(g)=="BUS";for(const auto& p:g.params)if(!p.gui){if(p.name=="GLYPH_DATA")cl::glyph::decode(p.value,font);if(p.name=="OUTPUT_POLARITY")low=p.value=="LOW";}}
 QPointer<Editor> owner(this);
 auto dialog=new CharacterRomEditor(font,low,bus,[owner,key](const cl::glyph::Font& data,bool activeLow,bool bus)->QString{
  if(!owner || owner->locked)return "The circuit is locked or no longer available.";
  const QString layout=bus?"BUS":"PINS";
  auto error=owner->pinLayoutChangeError(key,layout);if(!error.isEmpty())return error;
  bool found=false,different=false;const std::string glyphs=data==cl::glyph::defaults()?"DEFAULT":cl::glyph::encode(data),polarity=activeLow?"LOW":"HIGH";
  for(const auto& g:owner->file.pages[owner->pageIndex].gates)if(QString::fromStdString(g.uuid)==key&&g.libName=="GM_CHARACTER_ROM"){
   found=true;std::string oldFont="DEFAULT",oldMode="HIGH";for(const auto& p:g.params)if(!p.gui){if(p.name=="GLYPH_DATA")oldFont=p.value;if(p.name=="OUTPUT_POLARITY")oldMode=p.value;}
   different=oldFont!=glyphs||oldMode!=polarity||gatePinLayout(g)!=layout.toStdString();
  }
  if(!found)return "This Character ROM is no longer available.";if(!different)return {};
  owner->edit("Edit character ROM",[&](auto& file){for(auto& page:file.pages)for(auto& g:page.gates)if(QString::fromStdString(g.uuid)==key){
   auto set=[&](const char* name,const std::string& value,bool gui=false){for(auto& p:g.params)if(p.gui==gui&&p.name==name){p.value=value;return;}g.params.push_back({name,value,gui});};set("GLYPH_DATA",glyphs);set("OUTPUT_POLARITY",polarity);set("PIN_LAYOUT",layout.toStdString(),true);
  }});return {};
 });
 memoryDialogs.insert(key,dialog);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowModality(Qt::ApplicationModal);dialog->winId();if(auto window=QGuiApplication::focusWindow())dialog->windowHandle()->setTransientParent(window);
 auto recolor=[this,dialog]{auto p=dialog->palette();p.setColor(QPalette::Window,appearance->panel());p.setColor(QPalette::WindowText,appearance->text());p.setColor(QPalette::Base,appearance->background());p.setColor(QPalette::Text,appearance->text());p.setColor(QPalette::Button,appearance->raised());p.setColor(QPalette::ButtonText,appearance->text());p.setColor(QPalette::Highlight,appearance->accent());dialog->setPalette(p);DesktopDialogs::style(*dialog,*appearance);};
 recolor();connect(appearance,&Appearance::changed,dialog,recolor);connect(this,&Editor::sceneChanged,dialog,[exists,dialog]{if(!exists())dialog->close();});connect(this,&Editor::pageAboutToChange,dialog,&QDialog::close);connect(dialog,&QObject::destroyed,this,[this,key]{memoryDialogs.remove(key);});dialog->show();return true;
}
