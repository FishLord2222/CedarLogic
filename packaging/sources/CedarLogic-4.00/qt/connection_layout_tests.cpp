#include "Appearance.h"
#include "Editor.h"
#include "Settings.h"
#include "CharacterRomEditor.h"
#include "circuit_file_io.hpp"
#include "guiWire.h"
#include "render/Scene.h"
#include "render/RenderStyle.h"
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <chrono>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <tuple>
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void flush(){QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QApplication::processEvents();}
void waitFor(const std::function<bool()>& ready){QEventLoop loop;QTimer poll,limit;poll.setInterval(2);limit.setSingleShot(true);QObject::connect(&poll,&QTimer::timeout,[&]{if(ready())loop.quit();});QObject::connect(&limit,&QTimer::timeout,&loop,&QEventLoop::quit);poll.start();limit.start(15000);if(!ready())loop.exec();check(ready(),"Configurable component simulation did not settle");}
CharacterRomEditor* openRom(Editor& e,QPointF point){check(e.selectEditableAt(point)&&e.memoryDialog(),"Cannot open Character ROM options");for(auto w:QApplication::topLevelWidgets())if(w->objectName()=="characterRomDialog"&&w->isVisible())return dynamic_cast<CharacterRomEditor*>(w);throw std::runtime_error("Missing Character ROM options dialog");}
struct Captured : cl::render::Scene {
 std::vector<cl::render::Color> fills;int depth=0;
 void setViewport(const cl::render::Transform&)override{}
 void pushTransform(const cl::render::Transform&)override{++depth;}void popTransform()override{--depth;}
 void lines(const cl::render::Point*,size_t,const cl::render::Stroke&)override{}
 void polyline(const cl::render::Point*,size_t,const cl::render::Stroke&,bool)override{}
 void fillPolygon(const cl::render::Point*,size_t,const cl::render::Color& c)override{fills.push_back(c);}
 void fillCircle(cl::render::Point,float,const cl::render::Color& c)override{fills.push_back(c);}
 void strokeCircle(cl::render::Point,float,const cl::render::Stroke&)override{}
 void fillRect(cl::render::Point,cl::render::Point,const cl::render::Color&)override{}
 void text(cl::render::Point,const char*,float,const cl::render::Color&)override{check(depth==0,"Bus pin captions rotate with their body");}
};
bool same(cl::render::Color a,cl::render::Color b){return std::abs(a.r-b.r)<.002&&std::abs(a.g-b.g)<.002&&std::abs(a.b-b.b)<.002;}
void route(cl::WireInstance& wire,const std::vector<cl::XY>& points,cl::WireConn a,cl::WireConn b,int group){
 wire.segments.clear();
 for(size_t i=1;i<points.size();++i){auto p=points[i-1],q=points[i];if(p==q)continue;cl::WireSegment s;s.id=std::to_string(98000000+group*20+i);s.vertical=p.x==q.x;s.begin={std::min(p.x,q.x),std::min(p.y,q.y)};s.end={std::max(p.x,q.x),std::max(p.y,q.y)};wire.segments.push_back(s);}
 wire.segments.front().connects.push_back(a);wire.segments.back().connects.push_back(b);
 for(size_t i=1;i<wire.segments.size();++i){auto& before=wire.segments[i-1];auto& after=wire.segments[i];const auto joint=points[i];before.intersections.push_back({before.vertical?joint.y:joint.x,after.id});after.intersections.push_back({after.vertical?joint.y:joint.x,before.id});}
}
}
void testConnectionLayouts(Appearance& theme){
 appConfig().resourcesDir=CEDAR_SOURCE_RES;
 auto defaultRom=makeGate("GM_CHARACTER_ROM");check(defaultRom->getHotspotList().size()==10,"New Character ROM does not default to eight address pins");
 for(int i=0;i<8;++i){auto p=defaultRom->getHotspotList().at("CHAR_"+std::to_string(i));check(p.x==-5&&p.y==i-3.5,"Character ROM address order differs from other ROMs");}
 cl::GateInstance legacy{"820000","GM_CHARACTER_ROM",{},0,{}};check(makeGate(legacy)->getHotspotList().count("CHAR")==1,"Legacy bus Character ROM was interpreted as individual pins");
 {
  Editor e(&theme);e.setPlacement("GM_CHARACTER_ROM");e.placeAt({0,0});check(gatePinLayout(e.document().pages[0].gates.back())=="PINS","Placement did not save the new default input layout");
  auto d=openRom(e,{0,0});check(!d->findChild<QComboBox*>("glyphInputMode"),"Character ROM still offers a bus input selector");
  d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();flush();
  check(gatePinLayout(e.document().pages[0].gates.back())=="PINS","Editing the Character ROM changed its address pins");
 }
 {
  Editor e(&theme);e.edit("Load legacy Character ROM",[](auto& file){file.pages[0].gates.push_back({"820000","GM_CHARACTER_ROM",{0,0},0,{{"PIN_LAYOUT","BUS",true}}});});
  auto d=openRom(e,{0,0});check(!d->findChild<QComboBox*>("glyphInputMode"),"Legacy ROM exposed removed selector");
  d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();flush();
  check(gatePinLayout(e.document().pages[0].gates[0])=="BUS" && makeGate(e.document().pages[0].gates[0])->getHotspotList().count("CHAR"),"Editing a legacy ROM changed its saved address connection");
 }
 // Exhaust all 7-bit patterns plus DP in both electrical polarities.
 for(bool low:{false,true}){
  cl::GateInstance part{"820002","GK_SEGMENT_DISPLAY_7",{},0,{{"PIN_LAYOUT","BUS",true}}};auto gate=makeGate(part);gate->setGUIParam("ACTIVE_POLARITY",low?"LOW":"HIGH");
  check(gate->getHotspotList().size()==1&&gate->getHotspot("IN")->getBusLines()==8,"Seven-segment bus pins are incorrect");
  guiWire bus;bus.setIDs({1,2,3,4,5,6,7,8});gate->addConnection("IN",&bus);auto style=cl::render::RenderStyle::screen(true);auto on=style.customColor("signal.displayOn",{1,0,0});
  for(unsigned mask=0;mask<256;++mask){std::vector<StateType> values(8);for(int i=0;i<8;++i)values[i]=mask&(1u<<i)?ONE:ZERO;bus.setState(values);Captured scene;gate->drawToScene(scene,style);check(scene.fills.size()==8,"Seven-segment bus omitted a segment");for(int i=0;i<8;++i)check(same(scene.fills[i],on)==(bool(mask&(1u<<i))!=low),"Seven-segment bus mapping or polarity incorrect");}
 }
 // Verify the sixteen-bit display's bus bit order, states, polarity and caches.
 for(bool dark:{false,true})for(bool low:{false,true}){
  cl::GateInstance part{"820001","GL_SEGMENT_DISPLAY_16",{},0,{{"PIN_LAYOUT","BUS",true},{"ACTIVE_POLARITY",low?"LOW":"HIGH",true}}};auto gate=makeGate(part);gate->setGUIParam("ACTIVE_POLARITY",low?"LOW":"HIGH");
  check(gate->getHotspotList().size()==2&&gate->getHotspot("IN")->getBusLines()==16,"Bus display has wrong pin widths");check(gate->getHotspotList().at("IN_16").x==5&&gate->getHotspotList().at("IN_16").y==-3,"Bus mode moved the existing decimal-point pin");
  guiWire bus,dp;std::vector<IDType> ids;for(int i=0;i<16;++i)ids.push_back(i+1);bus.setIDs(ids);dp.setIDs({17});gate->addConnection("IN",&bus);gate->addConnection("IN_16",&dp);auto style=cl::render::RenderStyle::screen(dark);const auto on=style.customColor("signal.displayOn",{1,0,0});auto geometry=gate->geometryHash();
  for(unsigned sample=0;sample<150;++sample){unsigned mask=sample<17?1u<<sample:(sample*7919)&0x1ffff;std::vector<StateType> values(16);for(int i=0;i<16;++i)values[i]=mask&(1u<<i)?ONE:ZERO;bus.setState(values);dp.setState({StateType(mask&65536?ONE:ZERO)});Captured scene;gate->drawToScene(scene,style);check(scene.fills.size()==17,"Bus display lost segments or DP");for(int i=0;i<17;++i)check(same(scene.fills[i],on)==(bool(mask&(1u<<i))!=low),"Bus display bit mapping or active polarity is incorrect");check(gate->geometryHash()==geometry,"Bus state rebuilt static display geometry");}
  bus.setState(std::vector<StateType>(16,ZERO));dp.setState({ZERO});auto before=gate->appearanceHash();bus.setSubState(1,ONE);check(before!=gate->appearanceHash(),"Bus bit changes did not invalidate display appearance");
  for(auto state:{HI_Z,UNKNOWN,CONFLICT}){bus.setState(std::vector<StateType>(16,state));dp.setState({state});Captured scene;gate->drawToScene(scene,style);auto expected=state==UNKNOWN?style.customColor("signal.displayUnknown",style.unknownColor()):style.wire(state==HI_Z?cl::render::WireState::HiZ:cl::render::WireState::Conflict,false).color;for(auto color:scene.fills)check(same(color,expected),"Bus display lost diagnostic signal colors");}
  for(const char* angle:{"0","37","90","180","270"}){gate->setGUIParam("angle",angle);Captured scene;gate->drawToScene(scene,style);check(scene.depth==0,"Bus display transform leaked after rotation");}
 }
 Editor e(&theme);e.setRunning(false);
 e.edit("Direct Character ROM example",[](auto& file){file.pages.resize(1);file.generator="CedarLogic 4.00 Character ROM - direct segment bus";auto& p=file.pages[0];p.gates.clear();p.wires.clear();p.gates.push_back({"830000","GM_CHARACTER_ROM",{-10,0},0,{{"PIN_LAYOUT","PINS",true}}});p.gates.push_back({"830001","GL_SEGMENT_DISPLAY_16",{12,0},0,{{"PIN_LAYOUT","BUS",true}}});
  for(int i=0;i<8;++i){const double y=10.5-i*3;p.gates.push_back({std::to_string(830010+i),"AA_TOGGLE",{-30,y},0,{{"OUTPUT_NUM",65&(1<<i)?"1":"0",false}}});p.gates.push_back({std::to_string(830100+i),"AA_LABEL",{-35,y},0,{{"LABEL_TEXT",std::to_string(1<<i),true},{"TEXT_HEIGHT",".65",true}}});}
  p.gates.push_back({"830200","AA_LABEL",{-6,18},0,{{"LABEL_TEXT","Character ROM - direct display bus",true},{"TEXT_HEIGHT","1.1",true}}});p.gates.push_back({"830201","AA_LABEL",{-6,15},0,{{"LABEL_TEXT","Eight address pins / 16-bit SEG bus / separate decimal point",true},{"TEXT_HEIGHT",".65",true}}});p.gates.push_back({"830202","AA_LABEL",{-6,-13},0,{{"LABEL_TEXT","Initial code: 65 = A. Try 66 = B or 46 = decimal point.",true},{"TEXT_HEIGHT",".65",true}}});
 });
 auto connect=[&](QPointF a,QPointF b){auto from=e.pinAt(a,.01),to=e.pinAt(b,.01);check(!from.isEmpty()&&!to.isEmpty(),"Configurable-layout circuit pin missing");e.connectPins(from,to);};
 for(int i=0;i<8;++i)connect({-28,10.5-i*3},{-15,-3.5+i});connect({-5,1},{7,0});const auto data=e.document().pages[0].wires.back().ids;connect({-5,-1},{17,-3});const auto dp=e.document().pages[0].wires.back().ids[0];
 e.edit("Arrange example wires",[](auto& file){auto& wires=file.pages[0].wires;for(int i=0;i<8;++i){double sy=10.5-i*3,ty=-3.5+i,x=-24+i*.5;route(wires[i],{{-28,sy},{x,sy},{x,ty+.25},{-16,ty+.25},{-16,ty},{-15,ty}},{std::to_string(830010+i),"OUT_0"},{"830000","CHAR_"+std::to_string(i)},i);}route(wires[9],{{-5,-1},{-3,-1},{-3,-8},{20,-8},{20,-3},{17,-3}},{"830000","DP"},{"830001","IN_16"},9);});
 auto matches=[&](unsigned mask){if(e.simulationTime()==TIME_NONE)return false;for(int i=0;i<16;++i)if(e.wireState(data[i])!=((mask&(1u<<i))?ONE:ZERO))return false;return e.wireState(dp)==((mask&65536)?ONE:ZERO);};
 e.setRunning(true);waitFor([&]{return matches(cl::glyph::defaults()[65]);});const auto original=e.document();
 QTemporaryDir files;auto path=files.filePath("direct.cdl");QFile out(path);check(out.open(QIODevice::WriteOnly),"Cannot write direct-bus save fixture");out.write(QByteArray::fromStdString(cl::writeCircuitFile(original)));out.close();{Editor reopened(&theme);check(reopened.openPath(path,false),"Mixed pin/bus circuit could not be reopened");check(reopened.document().pages==original.pages,"Opening changed mixed pin/bus circuit wiring");}
 auto exported=qEnvironmentVariable("CEDAR_DIRECT_COMPONENT_EXAMPLE");if(!exported.isEmpty()){QFile f(exported);check(f.open(QIODevice::WriteOnly),"Cannot save direct component example");f.write(QByteArray::fromStdString(cl::writeCircuitFile(original)));}
 auto d=openRom(e,{-10,0});check(!d->findChild<QComboBox*>("glyphInputMode"),"Character ROM still offers direct bus input");d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();check(e.document().pages==original.pages,"Character ROM editor changed its wiring");d->reject();flush();
 check(e.selectEditableAt({12,0}),"Cannot select bus display");check(!e.applyParameters({{"gui:PIN_LAYOUT","PINS"}})&&e.document().pages==original.pages,"Display mode silently removed its segment bus");
 e.edit("Choose decimal point",[](auto& file){for(auto& g:file.pages[0].gates)for(int i=0;i<8;++i)if(g.uuid==std::to_string(830010+i))g.params[0].value=46&(1<<i)?"1":"0";});waitFor([&]{return matches(65536);});
 e.edit("Low-active direct display",[](auto& file){file.pages[0].gates[0].params.push_back({"OUTPUT_POLARITY","LOW",false});file.pages[0].gates[1].params.push_back({"ACTIVE_POLARITY","LOW",true});});waitFor([&]{return matches(65535);});
 e.edit("Disconnect address inputs",[](auto& file){file.pages[0].wires.erase(file.pages[0].wires.begin(),file.pages[0].wires.begin()+8);});
 e.edit("Disconnect segment bus",[&](auto& file){auto& wires=file.pages[0].wires;wires.erase(std::remove_if(wires.begin(),wires.end(),[&](const auto& w){return w.ids==data;}),wires.end());});check(e.selectEditableAt({12,0})&&e.applyParameters({{"gui:PIN_LAYOUT","PINS"}}),"Display could not change mode with only DP connected");check(e.document().pages[0].wires.size()==1&&e.document().pages[0].wires[0].ids[0]==dp,"Display mode changed the decimal-point wire");e.undo();check(gatePinLayout(e.document().pages[0].gates[1])=="BUS","Display mode undo failed");e.redo();check(gatePinLayout(e.document().pages[0].gates[1])=="PINS","Display mode redo failed");
 check(!e.helpIndex().isEmpty(),"Help index did not load");check(e.helpSearch("   ").isEmpty()&&e.helpSearch("qzxv-no-such-help-page").isEmpty(),"Empty or unmatched help search returns results");auto results=e.helpSearch("character segment");check(!results.isEmpty(),"Full-text help search cannot find Character ROM documentation");for(auto row:results)check(!row.toMap()["file"].toString().contains("Z80",Qt::CaseInsensitive),"Search restored a removed Z80 page");
 const auto start=std::chrono::steady_clock::now();for(int i=0;i<100;++i)e.helpSearch("segment bus");std::cerr<<"100 warm help searches ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<'\n';
 std::cerr<<"Connection layouts: new eight-pin default, legacy bus loading, Apply/Cancel/OK, guards, undo/redo, bus rendering/diagnostics/polarity/rotations, direct ROM-to-display simulation, DP and save/load passed\n";
}

void testChipBuses(Appearance& theme){
 struct MemoryWidth {const char* name;int address,data;bool bidirectional;};
 for(const auto& chip:std::vector<MemoryWidth>{{"AA_RAM_4x4",4,4,true},{"AE_RAM_8x8",8,8,true},{"AI_RAM_12x16",12,16,true},{"AM_RAM_16x16",16,16,true},{"BA_ROM_4x4",4,4,false},{"BE_ROM_8x8",8,8,false},{"BI_ROM_12x16",12,16,false},{"BM_ROM_16x16",16,16,false}}){
  cl::GateInstance part{"930000",chip.name,{0,0},0,{{"PIN_LAYOUT","BUS",true}}};auto model=makeGate(part);
  check(model->getHotspot("ADDRESS")&&model->getHotspot("ADDRESS")->getBusLines()==chip.address,"Memory address bus has wrong width");
  auto data=model->getHotspot(chip.bidirectional?"DATA":"DATA_OUT");check(data&&data->getBusLines()==chip.data,"Memory data bus has wrong width");
  for(const auto* angle:{"0","90","180","270"}){model->setGUIParam("angle",angle);Captured scene;model->drawToScene(scene,cl::render::RenderStyle::screen(true));check(scene.depth==0,"Memory bus symbol transform leaked");}
 }

 // Bus ends connect every bit to the individual chip inputs, including Character ROM.
 for(const auto& entry:std::vector<std::tuple<const char*,const char*,const char*,int>>{
   {"AE_FULLADDER_4BIT","IN","BV_4x1_BUS_END",4},{"BE_COMPARATOR_4BIT","IN","BV_4x1_BUS_END",4},
   {"BA_ROM_4x4","ADDRESS","BV_4x1_BUS_END",4},{"AA_RAM_4x4","ADDRESS","BV_4x1_BUS_END",4},
   {"GM_CHARACTER_ROM","CHAR","BW_8X1_BUS_END",8}}) {
  auto [type,prefix,adapter,count]=entry;Editor e(&theme);
  e.setPlacement(type);e.placeAt({0,0});e.setPlacement(adapter);e.placeAt({-25,0});
  auto chip=makeGate(type),end=makeGate(adapter);end->setGLcoords(-25,0);
  for(int i=0;i<count;++i){auto cp=chip->getHotspotList().at(std::string(prefix)+"_"+std::to_string(i));auto ep=end->getHotspotList().at("IN_"+std::to_string(i));
   auto from=e.pinAt({ep.x,ep.y},.01),to=e.pinAt({cp.x,cp.y},.01);check(!from.isEmpty()&&!to.isEmpty(),"Bus end or individual chip pin is missing");
   const auto before=e.document().pages[0].wires.size();e.connectPins(from,to);check(e.document().pages[0].wires.size()==before+1,"Bus end failed to connect an individual chip pin");}
  const auto saved=e.document();check(cl::readCircuitFile(cl::writeCircuitFile(saved))==saved,"Bus end connections failed circuit serialization");
 }
 // New chips expose individual pins only; old bus-layout files still load.
 for(const auto* type:{"AE_FULLADDER_4BIT","BE_COMPARATOR_4BIT","BA_ROM_4x4","AA_RAM_4x4"}){
  Editor editor(&theme);editor.setPlacement(type);editor.placeAt({0,0});check(editor.selectAt({0,0}),"Chip cannot be selected");
  check(gatePinLayout(editor.document().pages[0].gates[0])=="PINS","New chip did not use individual pins");
  for(const auto &field:editor.parameterFields())check(field.toMap()["key"]!="gui:PIN_LAYOUT","Chip still exposes a bus layout control");
  const auto original=editor.document();check(!editor.applyParameters({{"gui:PIN_LAYOUT","BUS"}}),"Removed bus layout can still be applied");
  check(editor.document()==original,"Rejected chip layout changed the circuit");
  const bool memory=std::string(type).find("ROM")!=std::string::npos||std::string(type).find("RAM")!=std::string::npos;
  if(memory){check(editor.memoryDialog(),"Memory contents editor did not open");QDialog* dialog=nullptr;
   for(auto w:QApplication::topLevelWidgets())if(w->objectName()=="memoryContentsDialog"&&w->isVisible())dialog=qobject_cast<QDialog*>(w);
   check(dialog&&!dialog->findChild<QComboBox*>("memoryConnectionMode")&&!dialog->findChild<QPushButton*>("memoryConnectionApply"),"Memory editor still exposes bus layouts");dialog->close();flush();}
 }
 for(const auto* type:{"AE_FULLADDER_4BIT","BE_COMPARATOR_4BIT","BA_ROM_4x4","AA_RAM_4x4"}){
  Editor e(&theme);e.setRunning(false);cl::CircuitFile f;f.pages.resize(1);auto& page=f.pages[0];
  page.gates={{"910000",type,{0,0},0,{{"PIN_LAYOUT","BUS",true}}},{"910001","DD_KEYPAD_HEX",{-35,15},0,{{"OUTPUT_NUM","9",false}}},{"910002","BV_4x1_BUS_END",{-20,15},0,{}},{"910003","DD_KEYPAD_HEX",{-35,-15},0,{{"OUTPUT_NUM","6",false}}},{"910004","BV_4x1_BUS_END",{-20,-15},0,{}},{"910005","AA_TOGGLE",{25,15},0,{{"OUTPUT_NUM","1",false}}}};
  const std::string t=type;bool memory=t.find("RAM")!=std::string::npos||t.find("ROM")!=std::string::npos;
  if(memory)page.gates[0].params.push_back({"Address:9","11",false});
  unsigned next=920000;auto net=[&](std::vector<cl::WireConn> connections,int width){cl::WireInstance wire;for(int i=0;i<width;++i)wire.ids.push_back(std::to_string(next++));cl::WireSegment seg;seg.id=std::to_string(next++);seg.begin={double(next%50),0};seg.end={double(next%50+1),0};seg.connects=connections;wire.segments.push_back(seg);auto ids=wire.ids;page.wires.push_back(wire);return ids;};
  for(int i=0;i<4;++i){net({{"910001","OUT_"+std::to_string(i)},{"910002","IN_"+std::to_string(i)}},1);net({{"910003","OUT_"+std::to_string(i)},{"910004","IN_"+std::to_string(i)}},1);}
  net({{"910002","OUT"},{"910000",memory?"ADDRESS":"IN"}},4);
  if(!memory)net({{"910004","OUT"},{"910000","IN_B"}},4);
  std::vector<std::string> out;
  if(memory){
   net({{"910005","OUT_0"},{"910000","ENABLE_0"}},1);
   if(t.find("AA_RAM")==0){
    page.gates.push_back({"910006","BI_TRI_STATE_4BIT",{30,0},0,{}});page.gates.push_back({"910007","BV_4x1_BUS_END",{40,0},0,{}});
    page.gates.push_back({"910008","AA_TOGGLE",{25,20},0,{{"OUTPUT_NUM","0",false}}});page.gates.push_back({"910009","AA_TOGGLE",{25,25},0,{{"OUTPUT_NUM","0",false}}});
    for(int i=0;i<4;++i){page.wires[2*i+1].segments[0].connects.push_back({"910006","IN_"+std::to_string(i)});net({{"910006","OUT_"+std::to_string(i)},{"910007","IN_"+std::to_string(i)}},1);}
    net({{"910008","OUT_0"},{"910000","write_enable"},{"910006","ENABLE_0"}},1);net({{"910009","OUT_0"},{"910000","write_clock"}},1);
    out=net({{"910000","DATA"},{"910007","OUT"}},4);
   } else out=net({{"910000","DATA_OUT"}},4);
  }
  else if(t.find("ADDER")!=std::string::npos)out=net({{"910000","OUT"}},4);
  else out=net({{"910000","A_greater_B"}},1);
  e.edit("Bus fixture",[&](auto& file){file=f;});e.setRunning(true);
  auto expected=memory?11u:t.find("ADDER")!=std::string::npos?15u:1u;
  waitFor([&]{if(e.simulationTime()==TIME_NONE)return false;for(size_t i=0;i<out.size();++i)if(e.wireState(out[i])!=((expected&(1u<<i))?ONE:ZERO))return false;return true;});
  if(memory){e.edit("Disable output",[](auto& doc){for(auto& g:doc.pages[0].gates)if(g.uuid=="910005")g.params[0].value="0";});waitFor([&]{for(auto& id:out)if(e.wireState(id)!=HI_Z)return false;return true;});e.edit("Enable output",[](auto& doc){for(auto& g:doc.pages[0].gates)if(g.uuid=="910005")g.params[0].value="1";});waitFor([&]{for(size_t i=0;i<out.size();++i)if(e.wireState(out[i])!=((11u&(1u<<i))?ONE:ZERO))return false;return true;});}
  if(t.find("AA_RAM")==0){
   auto set=[&](const char* id,const char* value){e.edit("Change input",[&](auto& doc){for(auto& g:doc.pages[0].gates)if(g.uuid==id)g.params[0].value=value;});};
   set("910008","1");waitFor([&]{for(size_t i=0;i<out.size();++i)if(e.wireState(out[i])!=((6u&(1u<<i))?ONE:ZERO))return false;return true;});
   set("910009","1");waitFor([&]{return e.gateValue("910000","Address:9")=="6";});set("910008","0");waitFor([&]{for(size_t i=0;i<out.size();++i)if(e.wireState(out[i])!=((6u&(1u<<i))?ONE:ZERO))return false;return true;});
  }
  auto raw=cl::writeCircuitFile(e.document());check(cl::readCircuitFile(raw).pages==e.document().pages,"Chip bus save round trip failed");
  check(e.selectAt({0,0}),"Bus chip not selectable");auto before=e.document();check(!e.pinLayoutChangeError("910000","PINS") .isEmpty(),"Changing a connected chip failed to guard wires");check(e.document().pages==before.pages,"Connection guard modified circuit");
 }
 std::cerr<<"Chip buses: adder 9+6=15, comparator 9>6, ROM and bidirectional RAM address 9=11, saved connections and guard passed\n";
}

void testLegacyComparatorConversion(Appearance& theme){
 Editor e(&theme);e.edit("Old preview comparator",[](auto& file){auto& page=file.pages[0];page.gates={
  {"960000","BE_COMPARATOR_4BIT",{0,0},0,{{"PIN_LAYOUT","BUS",true}}},
  {"960001","BV_4x1_BUS_END",{-18,12},0,{}},{"960002","GA_LED",{-16,0},0,{}}};page.wires.clear();});
 auto connect=[&](QPointF a,QPointF b){auto x=e.pinAt(a,.01),y=e.pinAt(b,.01);check(!x.isEmpty()&&!y.isEmpty(),"Legacy comparator test pin missing");e.connectPins(x,y);};
 connect({-8,0},{-17,0});const auto side=e.document().pages[0].wires;
 connect({-16,12},{-3.5,4});check(e.document().pages[0].wires.size()==2,"Legacy comparator bus did not connect");
 check(e.selectEditableAt({0,0}),"Old comparator has no conversion options");
 auto fields=e.parameterFields();check(fields.size()==1 && fields[0].toMap()["key"]=="gui:PIN_LAYOUT","Old comparator conversion option missing");
 auto connected=e.document();check(!e.applyParameters({{"gui:PIN_LAYOUT","PINS"}}),"Conversion discarded a connected bus");
 check(e.document()==connected,"Blocked conversion altered the circuit");
 auto data=e.pinAt({-3.5,4},.01);check(e.disconnectPin(data),"Could not disconnect the old comparator bus");
 check(e.selectEditableAt({0,0}) && e.applyParameters({{"gui:PIN_LAYOUT","PINS"}}),"Old comparator could not convert to individual pins");
 check(gatePinLayout(e.document().pages[0].gates[0])=="PINS" && e.document().pages[0].wires==side,"Conversion changed a side connection");
 auto individual=makeGate(e.document().pages[0].gates[0]);check(individual->getHotspotList().count("IN_0") && individual->getHotspotList().count("IN_B_3") && !individual->getHotspotList().count("IN"),"Converted comparator has the wrong pins");
 e.undo();check(gatePinLayout(e.document().pages[0].gates[0])=="BUS" && e.document().pages[0].wires==side,"Conversion undo changed side wires");
 e.redo();check(gatePinLayout(e.document().pages[0].gates[0])=="PINS" && e.document().pages[0].wires==side,"Conversion redo changed side wires");
 check(e.selectAt({0,0})&&!e.applyParameters({{"gui:PIN_LAYOUT","BUS"}}),"Converted comparator can switch back to bus mode");
 auto saved=e.document();check(cl::readCircuitFile(cl::writeCircuitFile(saved))==saved,"Converted comparator did not survive serialization");
}

void testComparatorSideConnections(Appearance& theme){
 testLegacyComparatorConversion(theme);
 Editor e(&theme);e.setRunning(false);
 e.edit("Comparator side wires",[](auto& file){file.pages.resize(1);auto& p=file.pages[0];p.gates.clear();p.wires.clear();p.gates.push_back({"940000","BE_COMPARATOR_4BIT",{0,0},0,{}});
  for(int i=0;i<3;++i){p.gates.push_back({std::to_string(940010+i),"AA_TOGGLE",{16.0,6.0-i*6.0},0,{{"OUTPUT_NUM",i==1?"1":"0",false}}});p.gates.push_back({std::to_string(940020+i),"GA_LED",{-16.0,6.0-i*6.0},0,{}});}
 });
 auto wire=[&](QPointF a,QPointF b){auto start=e.pinAt(a,.01),end=e.pinAt(b,.01);check(!start.isEmpty()&&!end.isEmpty(),"Comparator test pin missing");const auto count=e.document().pages[0].wires.size();e.connectPins(start,end);check(e.document().pages[0].wires.size()==count+1,"Comparator test wire was not connected");};
 for(int i=0;i<3;++i){wire({18,6.0-i*6.0},{8,2.0-i*2.0});wire({-8,2.0-i*2.0},{-17,6.0-i*6.0});}
 auto original=e.document();const auto sideWires=original.pages[0].wires;check(sideWires.size()==6,"Comparator fixture does not contain six side wires");
 e.setRunning(true);auto states=[&]{for(int i=0;i<3;++i){const auto expected=i==1?ONE:ZERO;if(e.wireState(sideWires[2*i].ids[0])!=expected||e.wireState(sideWires[2*i+1].ids[0])!=expected)return false;}return e.simulationTime()!=TIME_NONE;};waitFor(states);
 check(e.selectAt({0,0}),"Comparator is not selectable");
 check(!e.applyParameters({{"gui:PIN_LAYOUT","BUS"}}),"Comparator still accepts direct bus layout");
 check(e.document().pages[0].wires==sideWires,"Rejecting a bus layout altered comparator wires");
 e.edit("Change input",[](auto& file){for(auto& g:file.pages[0].gates){if(g.uuid=="940010")g.params[0].value="1";if(g.uuid=="940011")g.params[0].value="0";}});
 waitFor([&]{return e.wireState(sideWires[0].ids[0])==ONE && e.wireState(sideWires[1].ids[0])==ONE && e.wireState(sideWires[2].ids[0])==ZERO && e.wireState(sideWires[3].ids[0])==ZERO;});
 e.edit("Change input",[](auto& file){for(auto& g:file.pages[0].gates){if(g.uuid=="940010")g.params[0].value="0";if(g.uuid=="940011")g.params[0].value="1";}});waitFor(states);
 auto raw=cl::writeCircuitFile(e.document());check(cl::readCircuitFile(raw).pages==e.document().pages,"Side-connected comparator did not save and reload");
 QTemporaryDir saved;auto path=saved.filePath("comparator.cdl");QFile out(path);check(out.open(QIODevice::WriteOnly),"Cannot save comparator fixture");out.write(QByteArray::fromStdString(raw));out.close();{Editor reopened(&theme);check(reopened.openPath(path,false),"Side-connected bus comparator failed to reopen");check(reopened.document().pages[0].wires==sideWires,"Reopened comparator lost its side wires");}

 check(gatePinLayout(e.document().pages[0].gates[0])=="PINS","Comparator pin layout changed");
 std::cerr<<"Comparator individual pins and six side connections passed live simulation and save/load\n";
}
