#include "SharedModel.h"
#include "guiSegmentDisplay.h"
#include "PaletteDrag.h"
#include "RenderMode.h"
#include "Settings.h"
#include "render/SkiaProbe.h"
#include "render/Scene.h"
#include "render/RenderStyle.h"
#include <mutex>
#include <set>
#include <array>
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace {
template<class Base> class BusChipGate final : public Base {
  std::vector<lgHotspot> labels;
public:
  explicit BusChipGate(const LibraryGate& definition){for(const auto& p:definition.hotspots)if(p.busLines>1)labels.push_back(p);}
  void drawToScene(cl::render::Scene& scene,const cl::render::RenderStyle& style) override {
    Base::drawToScene(scene,style);const auto color=style.customColor("canvas.label",style.circuitColor());
    for(const auto& p:labels){const char* label=p.name=="ADDRESS"?"ADDR":p.name=="DATA_OUT"||p.name=="DATA"?"DATA":p.name=="IN_B"?"B":p.name=="IN"?"A":p.name=="OUT"?"SUM":p.name.c_str();
      float x=p.x,y=p.y;if(std::abs(x)>std::abs(y))x+=x<0?1.5f:-1.5f;else y+=y<0?1.5f:-1.5f;
      float wx=this->mModel[0]*x+this->mModel[4]*y+this->mModel[12],wy=this->mModel[1]*x+this->mModel[5]*y+this->mModel[13];
      scene.text({wx-cl::render::measuredTextWidth(label,.42f)/2,wy+cl::render::measuredTextHeight(.42f)/2},label,.42f,color);
    }
  }
};
class CharacterRomGate final : public guiGate {
public:
 void drawToScene(cl::render::Scene& scene,const cl::render::RenderStyle& style) override {
  guiGate::drawToScene(scene,style);
  const auto labelColor=style.customColor("canvas.label",style.circuitColor());
  auto text=[&](float x,float y,const char* value,float height){
   float wx=mModel[0]*x+mModel[4]*y+mModel[12],wy=mModel[1]*x+mModel[5]*y+mModel[13];
   scene.text({wx-cl::render::measuredTextWidth(value,height)/2,wy+cl::render::measuredTextHeight(height)/2},value,height,labelColor);
  };
  text(0,3.9f,"CHAR ROM",.65f);
  if(gparams["PIN_LAYOUT"]=="BUS")text(-2.6f,0,"CHAR",.45f);
  else for(int i=0;i<8;++i){const auto label=std::to_string(i);text(-3.5f,i-3.5f,label.c_str(),.42f);}
  text(2.6f,1,"SEG",.45f);text(2.6f,-1,"DP",.45f);
 }
};
// Keep the original decoder body, labels and hotspots. Only the output leads
// change, to make the saved polarity visible in every rendering/export path.
class DecoderGate final : public guiGate {
  const LibraryGate &definition;
  std::vector<GLPoint2f> originalVertices;
  std::vector<GateCircle> originalCircles;
  bool ready = false, low = false;
  void updateSymbol() {
    vertices = originalVertices; circles = originalCircles;
    if (low) for (const auto &pin : definition.hotspots) {
      if (pin.isInput) continue;
      bool added = false;
      for (size_t i = 0; i + 1 < vertices.size(); i += 2) {
        auto &a = vertices[i]; auto &b = vertices[i + 1];
        auto atPin = [&](const GLPoint2f &p) {
          return std::abs(p.x-pin.x)<1e-5 && std::abs(p.y-pin.y)<1e-5;
        };
        if (!atPin(a) && !atPin(b)) continue;
        auto &body = atPin(a) ? b : a;
        const float dx = pin.x-body.x, dy = pin.y-body.y;
        const float length = std::hypot(dx,dy);
        if (length < .8f || length > 1.2f) continue;
        const float ux = dx/length, uy = dy/length, radius = .2f;
        if (!added) {
          insertCircle(body.x+ux*radius,body.y+uy*radius,radius,24);
          added = true;
        }
        body.x += ux*radius*2; body.y += uy*radius*2;
      }
    }
    calcBBox(); updateBBoxes(true);
  }
public:
  explicit DecoderGate(const LibraryGate &def) : definition(def) {
    low = std::any_of(def.hotspots.begin(),def.hotspots.end(),
                     [](const auto &pin){return !pin.isInput && pin.isInverted;});
  }
  void initializeSymbol() {
    originalVertices = vertices; originalCircles = circles; ready = true;
    updateSymbol();
  }
  void setLogicParam(std::string name, std::string value) override {
    guiGate::setLogicParam(name,value);
    if (name=="OUTPUT_POLARITY" && (value=="LOW" || value=="HIGH")) {
      const bool desired = value=="LOW";
      if (low==desired) return;
      low = desired;
      if (ready) updateSymbol();
    }
  }
  unsigned long long geometryHash() const override {
    return (guiGate::geometryHash() ^ (low ? 1ULL : 0ULL)) * 1099511628211ULL;
  }
};
}
std::string decoderOutputPolarity(const LibraryGate &definition,
                                const cl::GateInstance &gate) {
  for (const auto &param : gate.params)
    if (!param.gui && param.name == "OUTPUT_POLARITY" &&
        (param.value == "HIGH" || param.value == "LOW")) return param.value;
  // Standard decoders are active high; the original decoder chip is active low.
  for (const auto &pin : definition.hotspots)
    if (!pin.isInput && pin.isInverted) return "LOW";
  return "HIGH";
}
Settings &appConfig() {
  static Settings value;
  return value;
}
GateLibrary &gateLibrary() {
  static GateLibrary value;
  return value;
}
PaletteDrag &paletteDrag() {
  static PaletteDrag value;
  return value;
}
RenderMode &renderMode() {
  static RenderMode value;
  return value;
}

DocumentIds::DocumentIds(const cl::CircuitFile &file) {
  static std::mutex mutex;
  static std::map<std::string, unsigned long> stableGates;
  static std::map<std::string, IDType> stableWires;
  static unsigned long gid = 1;
  static IDType wid = 1;
  std::lock_guard<std::mutex> guard(mutex);
  for (const auto &page : file.pages) {
    for (const auto &gate : page.gates) {
      if (!stableGates.count(gate.uuid))
        stableGates[gate.uuid] = gid++;
      if (!gates.emplace(gate.uuid, stableGates.at(gate.uuid)).second)
        throw std::runtime_error("Duplicate gate identifier");
      gateUuids.emplace(stableGates.at(gate.uuid), gate.uuid);
    }
    for (const auto &wire : page.wires)
      for (const auto &id : wire.ids) {
        if (!stableWires.count(id))
          stableWires[id] = wid++;
        if (!wires.emplace(id, stableWires.at(id)).second)
          throw std::runtime_error("Duplicate wire identifier");
      }
  }
}

std::string gatePinLayout(const cl::GateInstance &gate) {
  for(const auto& p:gate.params)if(p.gui && p.name=="PIN_LAYOUT") {
    if(p.value!="PINS" && p.value!="BUS")throw std::runtime_error("Unknown pin connection layout");
    return p.value;
  }
  return gate.libName=="GM_CHARACTER_ROM"?"BUS":"PINS";
}
const LibraryGate &gateDefinition(const cl::GateInstance &instance, LibraryGate &scratch, std::string *libraryName) {
  auto owner=gateLibrary().gateNameToLibrary.find(instance.libName);
  if(owner==gateLibrary().gateNameToLibrary.end())throw std::runtime_error("Unknown library gate: "+instance.libName);
  if(libraryName)*libraryName=owner->second;
  const auto& base=gateLibrary().libraries.at(owner->second).at(instance.libName);
  const bool memory=base.guiType=="RAM";
  const bool arithmetic=(base.logicType=="ADDER" || base.logicType=="COMPARE") && base.logicParams.at("INPUT_BITS")!="1";
  if(memory || arithmetic) {
    if(gatePinLayout(instance)!="BUS")return base;
    scratch=base;scratch.guiParams["PIN_LAYOUT"]="BUS";
    struct Group {std::string prefix;bool input;};
    const std::vector<Group> groups=memory?std::vector<Group>{{"ADDRESS",true},{"DATA_IN",true},{"DATA_OUT",false}}:
      std::vector<Group>{{"IN",true},{"IN_B",true},{"OUT",false}};
    for(const auto& group:groups){
      std::vector<lgHotspot> pins;
      for(const auto& h:base.hotspots)if(h.isInput==group.input && h.name.rfind(group.prefix+"_",0)==0){auto suffix=h.name.substr(group.prefix.size()+1);if(!suffix.empty()&&suffix.find_first_not_of("0123456789")==std::string::npos)pins.push_back(h);}
      if(pins.empty())continue;
      const auto h=pins.front();float x=0,y=0;for(auto pin:pins){x+=pin.x;y+=pin.y;}x/=pins.size();y/=pins.size();
      // Remove old bit-number labels next to the collapsed pins. They no
      // longer identify physical pins in bus mode; other captions stay intact.
      std::map<int,std::array<float,5>> labelBounds;
      for(const auto& line:base.shape)if(line.isLabel && line.labelGroup>=0){auto& box=labelBounds[line.labelGroup];if(!box[4])box={line.x1,line.y1,line.x1,line.y1,1};box[0]=std::min({box[0],line.x1,line.x2});box[1]=std::min({box[1],line.y1,line.y2});box[2]=std::max({box[2],line.x1,line.x2});box[3]=std::max({box[3],line.y1,line.y2});}
      std::set<int> oldLabels;
      for(const auto& label:labelBounds){const auto& q=label.second;const float cx=(q[0]+q[2])/2,cy=(q[1]+q[3])/2;for(const auto& pin:pins)if(std::hypot(cx-pin.x,cy-pin.y)<1.55f){oldLabels.insert(label.first);break;}}
      scratch.shape.erase(std::remove_if(scratch.shape.begin(),scratch.shape.end(),[&](const auto& line){return line.isLabel&&oldLabels.count(line.labelGroup);}),scratch.shape.end());
      float innerX=0,innerY=0;int found=0;
      for(const auto& pin:pins)for(const auto& line:base.shape){if(line.isLabel)continue;
        bool first=std::abs(line.x1-pin.x)<.001f&&std::abs(line.y1-pin.y)<.001f;
        bool second=std::abs(line.x2-pin.x)<.001f&&std::abs(line.y2-pin.y)<.001f;
        if(first||second){innerX+=first?line.x2:line.x1;innerY+=first?line.y2:line.y1;++found;break;}}
      scratch.shape.erase(std::remove_if(scratch.shape.begin(),scratch.shape.end(),[&](const auto& line){if(line.isLabel)return false;for(const auto& pin:pins)if((std::abs(line.x1-pin.x)<.001f&&std::abs(line.y1-pin.y)<.001f)||(std::abs(line.x2-pin.x)<.001f&&std::abs(line.y2-pin.y)<.001f))return true;return false;}),scratch.shape.end());
      if(found)scratch.shape.emplace_back(x,y,innerX/found,innerY/found);

      scratch.hotspots.erase(std::remove_if(scratch.hotspots.begin(),scratch.hotspots.end(),[&](const auto& v){for(auto p:pins)if(v.name==p.name&&v.isInput==p.isInput)return true;return false;}),scratch.hotspots.end());
      scratch.hotspots.emplace_back(group.prefix,group.input,x,y,h.isInverted,h.logicEInput,int(pins.size()));
    }
    if(memory) {
      auto in=std::find_if(scratch.hotspots.begin(),scratch.hotspots.end(),[](const auto& h){return h.name=="DATA_IN";});
      auto out=std::find_if(scratch.hotspots.begin(),scratch.hotspots.end(),[](const auto& h){return h.name=="DATA_OUT";});
      if(in!=scratch.hotspots.end()&&out!=scratch.hotspots.end()){in->name="DATA";scratch.hotspots.erase(out);}
    }
    return scratch;
  }
  if(instance.libName!="GM_CHARACTER_ROM" && instance.libName!="GL_SEGMENT_DISPLAY_16" && instance.libName!="GK_SEGMENT_DISPLAY_7")return base;
  if(gatePinLayout(instance)!="BUS")return base;
  scratch=base;scratch.guiParams["PIN_LAYOUT"]="BUS";scratch.hotspots.clear();scratch.shape.clear();
  auto line=[&](float ax,float ay,float bx,float by){scratch.shape.emplace_back(ax,ay,bx,by);};
  if(instance.libName=="GM_CHARACTER_ROM") {
    scratch.hotspots={{"CHAR",true,-5,0,false,"",8},{"SEG",false,5,1,false,"",16},{"DP",false,5,-1}};
    line(-4,-5,-4,5);line(-4,5,4,5);line(4,5,4,-5);line(4,-5,-4,-5);
    line(-5,0,-4,0);line(4,1,5,1);line(4,-1,5,-1);
  } else if(instance.libName=="GK_SEGMENT_DISPLAY_7") {
    scratch.hotspots={{"IN",true,-5,0,false,"",8}};
    line(-2.25f,-4,-2.25f,4);line(-2.25f,4,2.25f,4);line(2.25f,4,2.25f,-4);line(2.25f,-4,-2.25f,-4);
    line(-5,0,-2.25f,0);
  } else {
    scratch.hotspots={{"IN",true,-5,0,false,"",16},{"IN_16",true,5,-3}};
    line(-2.75f,-5,-2.75f,5);line(-2.75f,5,2.75f,5);line(2.75f,5,2.75f,-5);line(2.75f,-5,-2.75f,-5);
    line(-5,0,-2.75f,0);line(2.75f,-3,5,-3);
  }
  return scratch;
}
std::unique_ptr<guiGate> makeGate(const std::string &name, unsigned long id) {
  cl::GateInstance instance;instance.libName=name;
  if(name=="GM_CHARACTER_ROM")instance.params.push_back({"PIN_LAYOUT","PINS",true});
  return makeGate(instance,id);
}
std::unique_ptr<guiGate> makeGate(const cl::GateInstance &instance, unsigned long id) {
  const auto& name=instance.libName;
  std::string libraryName;
  LibraryGate scratch;const auto& def=gateDefinition(instance,scratch,&libraryName);
  std::unique_ptr<guiGate> gate;
  const auto &type = def.guiType;
  if (type == "CHARACTER_ROM")
    gate.reset(new CharacterRomGate);
  else if (def.logicType == "DECODER")
    gate.reset(new DecoderGate(def));
  else if (type == "SEGMENT_DISPLAY")
    gate.reset(new guiGateSEGMENT_DISPLAY);
  else if (type == "REGISTER")
    gate.reset(new guiGateREGISTER);
  else if (type == "TO" || type == "FROM")
    gate.reset(new guiTO_FROM);
  else if (type == "LABEL")
    gate.reset(new guiLabel);
  else if (type == "LED")
    gate.reset(new guiGateLED);
  else if (type == "TOGGLE")
    gate.reset(new guiGateTOGGLE);
  else if (type == "KEYPAD")
    gate.reset(new guiGateKEYPAD);
  else if (type == "PULSE")
    gate.reset(new guiGatePULSE);
  else if (type == "RAM")
    gate.reset(gatePinLayout(instance)=="BUS" ? static_cast<guiGate*>(new BusChipGate<guiGateRAM>(def)) : static_cast<guiGate*>(new guiGateRAM));
  else if ((def.logicType=="ADDER" || def.logicType=="COMPARE") && gatePinLayout(instance)=="BUS")
    gate.reset(new BusChipGate<guiGate>(def));
  else
    gate.reset(new guiGate);
  gate->setID(id);
  gate->setLibraryName(libraryName, name);
  for (auto l : def.shape)
    gate->insertLine(l.x1, l.y1, l.x2, l.y2, l.isLabel, l.labelGroup);
  for (auto a : def.arcs)
    gate->insertArc(a.cx, a.cy, a.r, a.startDeg, a.sweepDeg, a.isLabel);
  for (auto c : def.circles)
    gate->insertCircle(c.cx, c.cy, c.r, c.segs, c.isLabel);
  for (auto pin : def.hotspots) {
    gate->insertHotspot(pin.x, pin.y, pin.name, pin.busLines);
    if (pin.isInput)
      gate->declareInput(pin.name);
    else
      gate->declareOutput(pin.name);
  }
  for (auto p : def.guiParams)
    gate->setGUIParam(p.first, p.second);
  for (auto p : def.logicParams)
    gate->setLogicParam(p.first, p.second);
  if (auto decoder = dynamic_cast<DecoderGate *>(gate.get())) decoder->initializeSymbol();
  gate->calcBBox();
  gate->setGLcoords(0, 0);
  return gate;
}
