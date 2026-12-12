#include "Appearance.h"
#include "Editor.h"
#include "guiSegmentDisplay.h"
#include "guiWire.h"
#include "circuit_file_io.hpp"
#include "render/SkiaProbe.h"
#include <QDir>
#include <QFile>
#include <QEventLoop>
#include <QTimer>
#include <array>
#include <iostream>
#include <stdexcept>
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
bool same(cl::render::Color a,cl::render::Color b){return std::abs(a.r-b.r)<.002 && std::abs(a.g-b.g)<.002 && std::abs(a.b-b.b)<.002 && std::abs(a.a-b.a)<.002;}
struct Segments : cl::render::Scene {
  std::vector<cl::render::Color> fills;std::vector<std::vector<cl::render::Point>> outlines;
  std::vector<cl::render::Color> linesColors;std::vector<cl::render::Transform> transforms;
  std::vector<std::pair<cl::render::Point,std::string>> captions;int depth=0;
  void setViewport(const cl::render::Transform&)override{}
  void pushTransform(const cl::render::Transform& t)override{++depth;transforms.push_back(t);}
  void popTransform()override{--depth;}
  void lines(const cl::render::Point*,size_t,const cl::render::Stroke& s)override{linesColors.push_back(s.color);}
  void polyline(const cl::render::Point* p,size_t n,const cl::render::Stroke&,bool)override{outlines.emplace_back(p,p+n);}
  void fillPolygon(const cl::render::Point*,size_t,const cl::render::Color& c)override{fills.push_back(c);}
  void fillCircle(cl::render::Point,float,const cl::render::Color& c)override{fills.push_back(c);}
  void strokeCircle(cl::render::Point,float,const cl::render::Stroke&)override{}
  void fillRect(cl::render::Point,cl::render::Point,const cl::render::Color&)override{}
  void text(cl::render::Point p,const char* text,float,const cl::render::Color&)override{check(depth==0,"Segment pin labels are rotated with the body");captions.push_back({p,text});}
};
void waitFor(const std::function<bool()>& ready){
  QEventLoop loop;QTimer poll,limit;poll.setInterval(1);limit.setSingleShot(true);
  QObject::connect(&poll,&QTimer::timeout,[&]{if(ready())loop.quit();});QObject::connect(&limit,&QTimer::timeout,&loop,&QEventLoop::quit);
  poll.start();limit.start(15000);if(!ready())loop.exec();check(ready(),"Direct-display simulation did not settle");
}
const char* labels7[]={"A","B","C","D","E","F","G","DP"};
const char* labels16[]={"A1","A2","B","C","D1","D2","E","F","G1","G2","H","J","K","L","M","N","DP"};
void fixture(Editor& editor,int count){
  const unsigned mask=count==7?0x77u:((1u<<0)|(1u<<1)|(1u<<2)|(1u<<6)|(1u<<7)|(1u<<8)|(1u<<9)|(1u<<15));
  editor.setRunning(false);
  editor.edit("Direct-drive example",[&](auto& file){
    file.generator="CedarLogic 4.00 direct segment example";file.pages.resize(1);auto& p=file.pages[0];p.gates.clear();p.wires.clear();
    p.gates.push_back({"500000",count==7?"GK_SEGMENT_DISPLAY_7":"GL_SEGMENT_DISPLAY_16",{},0,{}});
    p.gates.push_back({"500001","AA_LABEL",{0,16},0,{{"LABEL_TEXT",std::to_string(count)+"-segment / direct drive",true},{"TEXT_HEIGHT","1.2",true}}});
    p.gates.push_back({"500002","AA_LABEL",{0,14},0,{{"LABEL_TEXT","One toggle per segment (active high)",true},{"TEXT_HEIGHT","0.65",true}}});
    for(int i=0;i<=count;++i){
      const bool right=count==16 && i>=9;const double y=12-3*(right?i-9:i),x=right?15:-15;
      p.gates.push_back({std::to_string(500100+i),"AA_TOGGLE",{x,y},right?180.0:0.0,{{"OUTPUT_NUM",mask&(1u<<i)?"1":"0",false}}});
      p.gates.push_back({std::to_string(500200+i),"AA_LABEL",{right?19.0:-19.0,y},0,{{"LABEL_TEXT",count==7?labels7[i]:labels16[i],true},{"TEXT_HEIGHT","0.7",true}}});
    }
  });
  auto model=makeGate(count==7?"GK_SEGMENT_DISPLAY_7":"GL_SEGMENT_DISPLAY_16");const auto pins=model->getHotspotList();
  for(int i=0;i<=count;++i){
    const bool right=count==16 && i>=9;const double y=12-3*(right?i-9:i);
    const auto point=pins.at("IN_"+std::to_string(i));
    auto from=editor.pinAt({right?13.0:-13.0,y},.01),to=editor.pinAt({point.x,point.y},.01);
    check(!from.isEmpty() && !to.isEmpty(),"Example segment pin is missing");editor.connectPins(from,to);
  }
  // Give example signals distinct trunks rather than overlapping auto routes.
  editor.edit("Example fan routing",[&](auto& file){
    for(int i=0;i<=count;++i){
      auto& w=file.pages[0].wires[i];const bool right=count==16 && i>=9;const int row=right?i-9:i;
      const double sy=12-3*row,sx=right?13:-13,ty=count==16?4-row:3.5-i,tx=right?5:-5;
      const double trunk=(right?1:-1)*(11-.5*std::abs(row-4));
      auto horizontal=[&](int part,double x1,double x2,double y){cl::WireSegment v;v.id=std::to_string(600000+i*3+part);v.begin={std::min(x1,x2),y};v.end={std::max(x1,x2),y};return v;};
      const cl::WireConn driver{std::to_string(500100+i),"OUT_0"},display{"500000","IN_"+std::to_string(i)};
      if(sy==ty){auto a=horizontal(0,sx,tx,sy);a.connects={driver,display};w.segments={a};continue;}
      auto a=horizontal(0,sx,trunk,sy),c=horizontal(2,trunk,tx,ty);cl::WireSegment b;
      b.id=std::to_string(600000+i*3+1);b.vertical=true;b.begin={trunk,std::min(sy,ty)};b.end={trunk,std::max(sy,ty)};
      a.connects={driver};c.connects={display};a.intersections={{trunk,b.id}};c.intersections={{trunk,b.id}};
      b.intersections={{sy,a.id},{ty,c.id}};w.segments={a,b,c};
    }
  });
  editor.step(40);waitFor([&]{
    if(editor.simulationTime()==TIME_NONE || editor.simulationTime()<40)return false;
    const auto& wires=editor.document().pages[0].wires;
    for(int i=0;i<=count;++i)if(editor.wireState(wires[i].ids[0])!=StateType(mask&(1u<<i)?ONE:ZERO))return false;
    return true;
  });
}
}
void testSegmentDisplays(Appearance& theme){
  using namespace cl::render;
  auto previous=theme.themeDocument();const auto mode=theme.mode();
  const auto themePath=QString::fromStdString(std::string(CEDAR_SOURCE_RES)+"/themes/Electric-Green.cedartheme.json");
  const auto id=theme.importThemeFile(themePath);check(!id.isEmpty(),"Electric Green theme failed native import");
  for(const auto& appearance:{QString("light"),QString("dark")}){
    check(theme.applyTheme(theme.findTheme(id),appearance),"Cannot apply Electric Green");
    auto style=theme.renderStyle();const auto on=style.customColor("signal.displayOn",Color());
    check(same(on,style.wire(WireState::High,false).color),"High wires and displays do not share Electric Green");
    for(int count:{7,16}){
      auto gate=makeGate(count==7?"GK_SEGMENT_DISPLAY_7":"GL_SEGMENT_DISPLAY_16");
      check(dynamic_cast<guiGateSEGMENT_DISPLAY*>(gate.get())!=nullptr,"Direct display uses the numeric renderer");
      check(gate->getHotspotList().size()==size_t(count+1),"Missing direct segment or decimal input");
      auto box=gate->getSelectionBBox();auto legacy=makeGate("GE_LED_DISPLAY_4BIT")->getSelectionBBox();
      const double aspect=(box.getRight()-box.getLeft())/(box.getTop()-box.getBottom());
      const double originalAspect=(legacy.getRight()-legacy.getLeft())/(legacy.getTop()-legacy.getBottom());
      check(std::abs(aspect/originalAspect-1)<.05,"Direct display proportions differ from the original numeric display");
      // Preview-16 circuit endpoints must remain at their existing coordinates.
      for(int i=0;i<=count;++i) {
        const bool right=count==16 && i>=9;const auto pin=gate->getHotspotList().at("IN_"+std::to_string(i));
        const double y=count==16?4-(right?i-9:i):3.5-i;
        check(pin.x==(right?5:-5) && pin.y==y,"Compact housing moved an existing circuit connection point");
      }
      std::array<guiWire,17> wires;
      for(const auto* polarity:{"HIGH","LOW"}) {
        gate->setGUIParam("ACTIVE_POLARITY",polarity);const bool low=std::string(polarity)=="LOW";
      for(int i=0;i<=count;++i){wires[i].setIDs({IDType(i+1)});wires[i].setState({ZERO});gate->addConnection("IN_"+std::to_string(i),&wires[i]);}
      const auto geometry=gate->geometryHash(),offAppearance=gate->appearanceHash();
      for(unsigned sample=0;sample<(count==7?256u:274u);++sample){
        const unsigned mask=count==7?sample:(sample<17?(1u<<sample):(sample*7919u)&0x1ffffu);
        for(int i=0;i<=count;++i)wires[i].setState({StateType(mask&(1u<<i)?ONE:ZERO)});
        Segments captured;gate->drawToScene(captured,style);
        check(captured.fills.size()==size_t(count+1),"Display does not render every segment plus DP");
        for(int i=0;i<=count;++i)check(same(captured.fills[i],on)==(bool(mask&(1u<<i))!=low),"Input lit the wrong segment or was numerically decoded");
        check(gate->geometryHash()==geometry,"A segment state invalidated the static geometry cache");
      }
      for(int i=0;i<=count;++i)wires[i].setState({ZERO});
      wires[0].setState({ONE});check(gate->appearanceHash()!=offAppearance,"Segment state did not invalidate appearance");
      for(auto state:{UNKNOWN,CONFLICT,HI_Z}){
        wires[0].setState({state});Segments captured;gate->drawToScene(captured,style);
        auto expected=state==UNKNOWN?style.customColor("signal.displayUnknown",style.unknownColor()):style.wire(state==CONFLICT?WireState::Conflict:WireState::HiZ,false).color;
        check(same(captured.fills[0],expected),"Display hid an unknown, floating or conflicting segment");
      }
      for(int i=0;i<=count;++i){int unused=0;gate->removeConnection("IN_"+std::to_string(i),unused);}
      Segments unconnected;gate->drawToScene(unconnected,style);
      for(const auto& c:unconnected.fills)check(!same(c,on),"Unconnected display lights as a valid high input");
      }
      for(auto angle:{"0","90","180","270","-90","450"}){
        gate->setGUIParam("angle",angle);gate->setGLcoords(7,-3);
        Segments rotated;gate->drawToScene(rotated,style);
        check(rotated.depth==0 && rotated.captions.size()==size_t(count+1),"Rotation lost upright segment pin captions");
        const auto actual=gate->getHotspotList();auto base=makeGate(count==7?"GK_SEGMENT_DISPLAY_7":"GL_SEGMENT_DISPLAY_16");auto m=gate->getModelMatrix();
        for(const auto& pin:base->getHotspotList()){
          const auto p=actual.at(pin.first);
          check(std::abs(p.x-(m[0]*pin.second.x+m[4]*pin.second.y+m[12]))<.001 && std::abs(p.y-(m[1]*pin.second.x+m[5]*pin.second.y+m[13]))<.001,"Rotation swapped segment pin identities");
        }
      }
      Segments printed;gate->drawToScene(printed,RenderStyle::print());
      check(printed.fills.empty() && printed.outlines.size()==size_t(count),"Monochrome export leaked lit states or omitted the segment outline");
    }
    auto numeric=makeGate("GE_LED_DISPLAY_4BIT");check(!dynamic_cast<guiGateSEGMENT_DISPLAY*>(numeric.get()),"Existing numeric display was replaced");
    Segments old;numeric->drawToScene(old,style);bool green=false;for(auto c:old.linesColors)green|=same(c,on);check(green,"Theme did not recolor existing numeric displays");
  }
  for(int count:{7,16}){
    Editor editor(&theme);fixture(editor,count);
    const auto file=editor.document();const auto bytes=cl::writeCircuitFile(file);
    check(cl::readCircuitFile(bytes)==file,"Direct-drive circuit failed file roundtrip");
    auto image=editor.circuitImage(1400,true,true);check(!image.isNull(),"Cannot render direct-drive example");
    check(editor.selectEditableAt({0,0}),"Display properties cannot be opened");
    auto polarity=[&]()->QVariant{for(auto field:editor.parameterFields()){auto f=field.toMap();if(f["key"]=="gui:ACTIVE_POLARITY")return f["value"];}return {};};check(editor.parameterFields().size()==2 && polarity()=="HIGH","Legacy/default display polarity is not active high");
    const auto beforePolarity=editor.document();
    check(!editor.applyParameters({{"gui:ACTIVE_POLARITY","INVALID"}}) && editor.document()==beforePolarity,"Invalid polarity was saved");
    auto highImage=editor.circuitImage(1400,true,true);
    check(editor.applyParameters({{"gui:ACTIVE_POLARITY","LOW"}}),"Cannot apply active-low display mode");
    check(polarity()=="LOW","Active-low mode did not apply");
    const auto lowFile=editor.document();const auto loadedLow=cl::readCircuitFile(cl::writeCircuitFile(lowFile));
    check(loadedLow==lowFile,"Active-low display mode failed file roundtrip");
    bool persisted=false;for(const auto& param:loadedLow.pages[0].gates[0].params)if(param.gui && param.name=="ACTIVE_POLARITY" && param.value=="LOW")persisted=true;
    check(persisted,"Polarity was not stored per display in the circuit");
    check(editor.circuitImage(1400,true,true)!=highImage,"Polarity did not redraw segment activation");
    editor.undo();check(polarity()=="HIGH","Polarity undo failed");
    editor.redo();check(polarity()=="LOW","Polarity redo failed");
    check(editor.applyParameters({{"gui:ACTIVE_POLARITY","HIGH"}}),"Cannot restore active-high mode");
    check(editor.document().pages[0].wires==file.pages[0].wires,"Polarity change moved or rewrote the wires");
    check(editor.selectAt({-15,12}),"Example toggle missing");check(editor.applyParameters({{"logic:OUTPUT_NUM","0"}}),"Cannot change live segment input");
    auto time=editor.simulationTime();editor.step(40);waitFor([&]{return editor.simulationTime()>=time+40;});
    check(editor.wireState(file.pages[0].wires[0].ids[0])==ZERO,"Direct segment did not receive the changed simulation value");
    check(editor.circuitImage(1400,true,true)!=image,"Live segment input did not redraw the display");
    auto dir=qEnvironmentVariable("CEDAR_SEGMENT_EXAMPLES");
    if(!dir.isEmpty()){
      QDir().mkpath(dir);const auto name=QString::number(count)+"-Segment-Direct-Drive";
      QFile output(dir+"/"+name+".cdl");check(output.open(QIODevice::WriteOnly),"Cannot save example");output.write(QByteArray::fromStdString(bytes));output.close();
      check(image.save(dir+"/"+name+".png"),"Cannot save display evidence");
    }
  }
  const auto evidence=qEnvironmentVariable("CEDAR_DISPLAY_LAYOUT_EVIDENCE");
  if(!evidence.isEmpty()) {
    auto original=makeGate("GE_LED_DISPLAY_4BIT"),direct7=makeGate("GK_SEGMENT_DISPLAY_7"),direct16=makeGate("GL_SEGMENT_DISPLAY_16");
    original->setLogicParam("CURRENT_VALUE","8");original->setGLcoords(0,-.5);direct7->setGLcoords(12,0);direct16->setGLcoords(24,0);
    std::array<guiWire,17> wires;for(int i=0;i<17;++i){wires[i].setIDs({IDType(i+1)});wires[i].setState({ONE});direct16->addConnection("IN_"+std::to_string(i),&wires[i]);if(i<8)direct7->addConnection("IN_"+std::to_string(i),&wires[i]);}
    check(cl::render::skiaRenderToPng(evidence.toUtf8().constData(),1200,620,[&](Scene& scene){
      Transform view;view.a=32;view.d=-32;view.e=170;view.f=340;scene.setViewport(view);
      auto style=RenderStyle::screen(false);original->drawToScene(scene,style);direct7->drawToScene(scene,style);direct16->drawToScene(scene,style);
      int index=0;for(const char* title:{"Original numeric","7-segment direct","16-segment direct"}){
        const float w=measuredTextWidth(title,.6f);scene.text(Point(index*12-w/2,7.4f),title,.6f,Color(0,0,0));++index;
      }
    }),"Cannot render proportional display comparison");
    for(int i=0;i<17;++i){int unused=0;direct16->removeConnection("IN_"+std::to_string(i),unused);if(i<8)direct7->removeConnection("IN_"+std::to_string(i),unused);}
  }
  check(theme.applyTheme(previous,mode),"Cannot restore theme after segment tests");
  std::cout<<"Direct displays: 7-segment exhaustive patterns, 16-segment one-hot/random masks, DP, both polarities, five states, persistence/undo, compact proportions, fixed pins, theme import, upright labels, rotations, static/appearance caches, simulation, save/load and colored/monochrome export passed\n";
}
