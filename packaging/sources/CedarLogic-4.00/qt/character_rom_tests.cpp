#include "Editor.h"
#include "Appearance.h"
#include "CharacterRomEditor.h"
#include "circuit_file_io.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <iostream>
#include <stdexcept>
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void waitFor(const std::function<bool()>& ready){QEventLoop loop;QTimer poll,limit;poll.setInterval(2);limit.setSingleShot(true);QObject::connect(&poll,&QTimer::timeout,[&]{if(ready())loop.quit();});QObject::connect(&limit,&QTimer::timeout,&loop,&QEventLoop::quit);poll.start();limit.start(15000);if(!ready())loop.exec();check(ready(),"Character ROM simulation did not settle");}
CharacterRomEditor* dialog(Editor& e){check(e.selectEditableAt({-12,0}),"Character ROM options not selectable");check(e.memoryDialog(),"Character ROM editor did not open");for(auto w:QApplication::topLevelWidgets())if(w->objectName()=="characterRomDialog"&&w->isVisible())return dynamic_cast<CharacterRomEditor*>(w);throw std::runtime_error("Missing glyph editor");}
void flush(){QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QApplication::processEvents();}
}
void testCharacterRom(Appearance& theme){
 cl::glyph::Font parsed{};QString error;auto font=cl::glyph::defaults();font[255]=0x10001;
 check(readCharacterFont(characterFontJson(font),parsed,error)&&font==parsed,"Font JSON round trip lost custom glyphs");
 const auto before=parsed;
 for(auto bytes:{QByteArray("{}"),characterFontJson(font).replace("65537","131072"),characterFontJson(font).replace("65537","65537.5"),characterFontJson(font).replace("\"A1\"","\"BAD\"")}){
  check(!readCharacterFont(bytes,parsed,error)&&parsed==before,"Invalid font was accepted or partly replaced the draft");
 }
 Editor e(&theme);e.setRunning(false);
 e.edit("Character ROM example",[](auto& file){file.pages.resize(1);auto& p=file.pages[0];p.gates.clear();p.wires.clear();file.generator="CedarLogic 4.00 character ROM example";
  p.gates.push_back({"710000","GM_CHARACTER_ROM",{-12,0},0,{}});
  p.gates.push_back({"710001","BW_8X1_BUS_END",{-25,0},0,{}});
  p.gates.push_back({"710002","BX_16X1_BUS_END",{3,1},0,{}});
  p.gates.push_back({"710003","GL_SEGMENT_DISPLAY_16",{17,0},0,{}});
  for(int i=0;i<8;++i)p.gates.push_back({std::to_string(710010+i),"AA_TOGGLE",{-36,(3.5-i)*3},0,{{"OUTPUT_NUM",(65&(1<<i))?"1":"0",false}}});
  p.gates.push_back({"710100","AA_LABEL",{-12,16},0,{{"LABEL_TEXT","Character ROM / custom 16-segment glyphs",true},{"TEXT_HEIGHT","1.1",true}}});
  p.gates.push_back({"710101","AA_LABEL",{-12,13},0,{{"LABEL_TEXT","Code 65 (A) - right-click the ROM to edit glyphs",true},{"TEXT_HEIGHT","0.65",true}}});
  for(int i=0;i<8;++i)p.gates.push_back({std::to_string(710110+i),"AA_LABEL",{-40,(3.5-i)*3},0,{{"LABEL_TEXT",std::to_string(1<<i),true},{"TEXT_HEIGHT",".65",true}}});
 });
 auto connect=[&](QPointF a,QPointF b){auto from=e.pinAt(a,.01),to=e.pinAt(b,.01);check(!from.isEmpty()&&!to.isEmpty(),"Demo bus or segment pin missing");e.connectPins(from,to);};
 for(int i=0;i<8;++i)connect({-34,(3.5-i)*3},{-27,-3.5+i});
 connect({-23,0},{-17,0});connect({-7,1},{5,1});
 const auto bus=e.document().pages[0].wires.back().ids;check(bus.size()==16,"ROM SEG output must be a 16-bit bus");
 const auto display=makeGate("GL_SEGMENT_DISPLAY_16")->getHotspotList();
 for(int i=0;i<16;++i){auto p=display.at("IN_"+std::to_string(i));connect({1,-6.5+i},{17+p.x,p.y});}
 connect({-7,-1},{22,-3});const auto dp=e.document().pages[0].wires.back().ids.at(0);
 auto matches=[&](uint32_t mask){if(e.simulationTime()==TIME_NONE)return false;for(int i=0;i<16;++i)if(e.wireState(bus[i])!=((mask&(1u<<i))?ONE:ZERO))return false;return e.wireState(dp)==((mask&(1u<<16))?ONE:ZERO);};
 e.setRunning(true);waitFor([&]{return matches(cl::glyph::defaults()[65]);});
 const auto original=e.document();
 auto d=dialog(e);auto canvas=d->findChild<QWidget*>("glyphCanvas");auto glyph=dynamic_cast<GlyphCanvas*>(canvas);check(glyph&&glyph->mask()==cl::glyph::defaults()[65],"Editor did not load the A glyph");
 const auto pos=glyph->segmentCenter(16);QMouseEvent click(QEvent::MouseButtonPress,pos,glyph->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(glyph,&click);
 check(glyph->mask()==(cl::glyph::defaults()[65]^(1u<<16)),"Clicking DP changed the wrong segment");d->reject();flush();check(e.document().pages==original.pages,"Cancel changed circuit glyphs");
 d=dialog(e);d->findChild<QLineEdit*>("glyphMask")->setText("10001");auto buttons=d->findChild<QDialogButtonBox*>();buttons->button(QDialogButtonBox::Apply)->click();waitFor([&]{return matches(0x10001);});check(d->isVisible(),"Apply closed the editor");
 auto saved=cl::readCircuitFile(cl::writeCircuitFile(e.document()));check(saved.pages==e.document().pages,"Circuit save/load lost glyph data");
 d->reject();flush();e.undo();waitFor([&]{return matches(cl::glyph::defaults()[65]);});e.redo();waitFor([&]{return matches(0x10001);});
 d=dialog(e);d->findChild<QComboBox*>("glyphPolarity")->setCurrentIndex(1);d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();flush();waitFor([&]{return matches(0x10001^cl::glyph::maximum);});e.undo();waitFor([&]{return matches(0x10001);});e.undo();waitFor([&]{return matches(cl::glyph::defaults()[65]);});
 d=dialog(e);d->findChild<QSpinBox*>("glyphCode")->setValue(255);d->findChild<QLineEdit*>("glyphMask")->setText("1FFFF");d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();check(d->fontData()[255]==cl::glyph::maximum,"Custom code 255 cannot be edited");
 d->findChild<QLineEdit*>("glyphMask")->setText("ZZZZ");auto snapshot=e.document();d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();check(d->isVisible()&&e.document().pages==snapshot.pages,"Invalid mask was saved");d->reject();flush();e.undo();
 auto demo=qEnvironmentVariable("CEDAR_CHARACTER_DEMO");if(!demo.isEmpty()){QFile f(demo);check(f.open(QIODevice::WriteOnly),"Cannot write ROM demo");f.write(QByteArray::fromStdString(cl::writeCircuitFile(e.document())));}
 auto image=qEnvironmentVariable("CEDAR_CHARACTER_EDITOR_IMAGE");if(!image.isEmpty()){d=dialog(e);QApplication::processEvents();check(d->grab().save(image),"Cannot capture glyph editor");d->reject();flush();}
 std::cerr<<"Character ROM: bus simulation, click editing, Apply/OK/Cancel, invalid data, undo/redo, polarity, circuit persistence and font JSON passed\n";
}
