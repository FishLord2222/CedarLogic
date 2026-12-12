#include "Appearance.h"
#include "SharedModel.h"
#include "Simulation.h"
#include "circuit_file_io.hpp"
#include "migrate.hpp"
#include "render/RenderStyle.h"
#include "render/SkiaProbe.h"
#include <QEventLoop>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <fstream>
#include <cmath>
#include <sstream>
#include <iostream>
#include <stdexcept>
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}

struct Capture : cl::render::Scene {
  cl::render::Color color;
  std::vector<cl::render::Color> colors;
  std::vector<std::pair<cl::render::Point,float>> bubbles;
  std::vector<std::vector<cl::render::Point>> lineBatches;
  std::vector<std::pair<cl::render::Point,cl::render::Point>> rectangles;
  bool drawn = false;
  float width = 0;
  int depth = 0, textDepth = 0;
  void setViewport(const cl::render::Transform &) override {}
  void pushTransform(const cl::render::Transform &) override { ++depth; }
  void popTransform() override { --depth; }
  void lines(const cl::render::Point *points, size_t count,
             const cl::render::Stroke &s) override {
    lineBatches.emplace_back(points,points+count);
    color = s.color;width=s.width;colors.push_back(s.color);
    drawn = true;
  }
  void polyline(const cl::render::Point *, size_t, const cl::render::Stroke &s,
                bool) override { colors.push_back(s.color); }
  void fillPolygon(const cl::render::Point *, size_t,
                   const cl::render::Color &c) override { colors.push_back(c); }
  void fillCircle(cl::render::Point, float,
                  const cl::render::Color &c) override { colors.push_back(c); }
  void strokeCircle(cl::render::Point point, float radius,
                    const cl::render::Stroke &s) override { colors.push_back(s.color);bubbles.push_back({point,radius}); }
  void fillRect(cl::render::Point a, cl::render::Point b,
                const cl::render::Color &c) override { colors.push_back(c);rectangles.push_back({a,b}); }
  void text(cl::render::Point, const char *, float,
            const cl::render::Color &c) override { textDepth = depth;colors.push_back(c); }
};
int main(int argc, char **argv) {
  QTemporaryDir tmp;
  qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
  QGuiApplication app(argc, argv);
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
  try {
    gateLibrary().libParser =
        LibraryParse(std::string(CEDAR_SOURCE_RES) + "/cl_gatedefs.xml");
    cl::render::setFontSearchDir((std::string(CEDAR_SOURCE_RES) + "/").c_str());
    for (auto &lib : gateLibrary().libraries)
      for (auto &g : lib.second) {
        auto model = makeGate(g.first);
        require(!model->getModelDrawBBox().empty(), "Gate geometry missing");
      }
    Appearance appearance;
    require(!appearance.editorSettings()["sidebarNames"].toBool(),
            "Sidebar names are not hidden by default");
    // The Qt document stores angles as doubles, including decimal spellings.
    // Rotated named links need the same text counter-rotation as integer angles.
    for (auto type : {"DA_FROM", "DE_TO"})
      for (auto angle : {"90", "90.000000", "180", "180.000000",
                         "-180.000000", "540.000000", "0.000000", "270.000000"}) {
        auto gate = makeGate(type);
        gate->setGUIParam("angle", angle);
        gate->setGLcoords(0, 0);
        Capture capture;
        gate->drawToScene(capture, cl::render::RenderStyle::screen(true));
        bool flipped = std::string(angle) != "0.000000" &&
                       std::string(angle) != "270.000000";
        require(capture.textDepth == (flipped ? 2 : 1) && capture.depth == 0,
                "Named-link text lost its rotation correction");
      }
    // Preserve screen reading order (0..3, 4..7, 8..B, C..F), upright
    // strokes, matching clicks, and selection highlights at every orientation.
    auto keypad=makeGate("DD_KEYPAD_HEX");
    Capture originalKeys;keypad->drawToScene(originalKeys,cl::render::RenderStyle::screen(true));
    const auto labels=originalKeys.lineBatches.back();
    for(auto angle:{"0","90.000000","180","270","-90","450","360"}) {
      keypad->setGUIParam("angle",angle);keypad->setGLcoords(17,-11);
      auto m=keypad->getModelMatrix();
      struct Cell {double x1,y1,x2,y2,wx,wy;};std::vector<Cell> cells;
      for(int digit=0;digit<16;++digit) {
        std::string name="KEYPAD_BOX_";name+="0123456789ABCDEF"[digit];
        std::istringstream input(keypad->getGUIParam(name));char comma;Cell c;
        input>>c.x1>>comma>>c.y1>>comma>>c.x2>>comma>>c.y2;
        double x=(c.x1+c.x2)/2,y=(c.y1+c.y2)/2;
        c.wx=m[0]*x+m[4]*y;c.wy=m[1]*x+m[5]*y;cells.push_back(c);
      }
      auto displayCells=cells;
      std::sort(displayCells.begin(),displayCells.end(),[](const Cell&a,const Cell&b){
        if(std::lround(a.wy*1000)!=std::lround(b.wy*1000))return a.wy>b.wy;
        return a.wx<b.wx;
      });
      Capture rotatedKeys;keypad->drawToScene(rotatedKeys,cl::render::RenderStyle::screen(true));
      const auto actual=rotatedKeys.lineBatches.back();
      require(actual.size()==labels.size(),"Rotation changed keypad digit geometry");
      for(size_t i=0;i+1<labels.size();i+=2) {
        bool found=false;
        for(int digit=0;digit<16;++digit) {
          const auto& source=cells[digit];const auto& target=displayCells[digit];
          if(labels[i].x<source.x1 || labels[i].x>source.x2 || labels[i].y<source.y1 || labels[i].y>source.y2)continue;
          found=true;
          for(auto j:{i,i+1})require(actual[j].x>=target.x1-.001 && actual[j].x<=target.x2+.001 && actual[j].y>=target.y1-.001 && actual[j].y<=target.y2+.001,
                                     "Keypad digit changed its visible reading order");
          break;
        }
        require(found,"Keypad glyph has no associated button");
        double dx=actual[i+1].x-actual[i].x,dy=actual[i+1].y-actual[i].y;
        double wx=m[0]*dx+m[4]*dy,wy=m[1]*dx+m[5]*dy;
        double bx=labels[i+1].x-labels[i].x,by=labels[i+1].y-labels[i].y;
        if(bx*bx+by*by>1e-8)
          require(std::abs(bx*wy-by*wx)<.0001 && bx*wx+by*wy>0,"Keypad digit is not upright");
      }
      for(int digit=0;digit<16;++digit) {
        const auto& cell=displayCells[digit];
        for(double u:{.2,.5,.8})for(double v:{.2,.5,.8}) {
          double x=cell.x1+(cell.x2-cell.x1)*u,y=cell.y1+(cell.y2-cell.y1)*v;
          std::unique_ptr<klsMessage::Message_SET_GATE_PARAM> hit(keypad->checkClick(m[0]*x+m[4]*y+m[12],m[1]*x+m[5]*y+m[13]));
          require(hit && hit->paramValue==std::to_string(digit),"Screen-order keypad button produced the wrong value");
        }
        Capture selected;keypad->drawToScene(selected,cl::render::RenderStyle::screen(true));
        require(selected.rectangles.size()==1,"Missing keypad value highlight");
        const auto& rect=selected.rectangles.front();
        require(std::abs(rect.first.x-cell.x1)<.001 && std::abs(rect.first.y-cell.y1)<.001 &&
                std::abs(rect.second.x-cell.x2)<.001 && std::abs(rect.second.y-cell.y2)<.001,
                "Keypad highlight disagrees with visible value");
      }
    }
    for(auto name:{"BA_DECODER_2x4","BE_DECODER_3x8","BI_DECODER_4x16","3x8 Decoder Chip"}) {
      auto gate=makeGate(name);
      const auto& def=gateLibrary().libraries.at(gate->getLibraryName()).at(name);
      const auto labels=gate->getLabelVertices();std::vector<int> groups;
      std::map<int,klsBBox> bounds;
      for(const auto& line:def.shape)if(line.isLabel) {
        require(line.labelGroup>=0,"Decoder caption lost its parsed group");
        groups.push_back(line.labelGroup);groups.push_back(line.labelGroup);
        bounds[line.labelGroup].addPoint(GLPoint2f(line.x1,line.y1));
        bounds[line.labelGroup].addPoint(GLPoint2f(line.x2,line.y2));
      }
      require(!bounds.empty() && labels.size()==groups.size(),"Missing decoder label groups");
      for(auto angle:{"0","90.000000","180","270","-90","450","360"}) {
        gate->setGUIParam("angle",angle);gate->setGLcoords(13,-9);
        Capture capture;gate->drawToScene(capture,cl::render::RenderStyle::screen(true));
        const auto actual=capture.lineBatches.back();auto m=gate->getModelMatrix();
        require(actual.size()==labels.size(),"Rotation changed decoder caption geometry");
        std::map<int,klsBBox> worldBounds;
        for(size_t j=0;j<actual.size();++j)
          worldBounds[groups[j]].addPoint(GLPoint2f(m[0]*actual[j].x+m[4]*actual[j].y+m[12],m[1]*actual[j].x+m[5]*actual[j].y+m[13]));
        for(auto& group:bounds) {
          auto lo=group.second.getBottomLeft(),hi=group.second.getTopRight();
          double x=(lo.x+hi.x)/2,y=(lo.y+hi.y)/2;
          auto actualLo=worldBounds[group.first].getBottomLeft(),actualHi=worldBounds[group.first].getTopRight();
          require(std::abs((actualLo.x+actualHi.x)/2-(m[0]*x+m[4]*y+m[12]))<.001 &&
                  std::abs((actualLo.y+actualHi.y)/2-(m[1]*x+m[5]*y+m[13]))<.001,
                  "Decoder caption moved away from its original pin");
          if(std::string(name)=="3x8 Decoder Chip" && std::abs(m[1])>.5 && std::abs(x)>2.5)
            require(actualHi.x-actualLo.x<=.801,"Rotated chip captions overlap neighboring pin columns");
        }
        for(size_t j=0;j+1<labels.size();j+=2) {
          double dx=actual[j+1].x-actual[j].x,dy=actual[j+1].y-actual[j].y;
          double wx=m[0]*dx+m[4]*dy,wy=m[1]*dx+m[5]*dy;
          double bx=labels[j+1].x-labels[j].x,by=labels[j+1].y-labels[j].y;
          if(bx*bx+by*by>1e-8)
            require(std::abs(bx*wy-by*wx)<.001 && bx*wx+by*wy>0,"Decoder caption is rotated or mirrored");
        }
      }
    }
    if(argc==3 && QString::fromLocal8Bit(argv[1])=="--decoder-evidence") {
      require(cl::render::skiaRenderToPng(argv[2],1440,1200,[&](cl::render::Scene& scene){
        cl::render::Transform view;view.a=9;view.d=-9;view.e=720;view.f=600;scene.setViewport(view);
        const char* names[]={"BA_DECODER_2x4","BE_DECODER_3x8","BI_DECODER_4x16","3x8 Decoder Chip"};
        const char* angles[]={"0","90","180","270"};
        for(int row=0;row<4;++row)for(int col=0;col<4;++col) {
          auto gate=makeGate(names[row]);float x=-55+col*36.7f,y=45-row*30;
          gate->setGUIParam("angle",angles[col]);gate->setGLcoords(x,y);gate->drawToScene(scene,cl::render::RenderStyle::screen(false));
          std::string caption=std::string(names[row])+" / "+angles[col];
          scene.text(cl::render::Point(x-12,y+12),caption.c_str(),1.1f,cl::render::Color(0,0,0));
        }
      }),"Could not render decoder rotation evidence");
    }
    if(argc==3 && QString::fromLocal8Bit(argv[1])=="--keypad-evidence") {
      require(cl::render::skiaRenderToPng(argv[2],1000,760,[&](cl::render::Scene &scene){
        cl::render::Transform view;view.a=22;view.d=-22;view.e=500;view.f=380;scene.setViewport(view);
        const char *angles[]={"0","90","180","270"};
        const char *captions[]={"0 deg","90 deg","180 deg","270 deg"};
        for(int i=0;i<4;++i) {
          float x=i%2?11.5f:-11.5f,y=i<2?8.0f:-8.0f;
          keypad->setGUIParam("angle",angles[i]);keypad->setGLcoords(x,y);keypad->setLogicParam("OUTPUT_NUM","15");
          keypad->drawToScene(scene,cl::render::RenderStyle::screen(false));
          scene.text(cl::render::Point(x-3,y+8),captions[i],1.0f,cl::render::Color(0,0,0));
        }
      }),"Could not render keypad orientation evidence");
    }
    auto beforeDark = cl::render::RenderStyle::screen(true),
         beforeLight = cl::render::RenderStyle::screen(false);
    for (auto accent : {"Teal", "Blue", "Purple", "Orange", "Green", "Rose"})
      for (auto mode : {"dark", "light"}) {
        appearance.setMode(mode);
        appearance.setAccentName(accent);
        auto style = cl::render::RenderStyle::screen(appearance.dark());
        auto baseline = appearance.dark() ? beforeDark : beforeLight;
        for (auto state :
             {cl::render::WireState::Low, cl::render::WireState::High,
              cl::render::WireState::HiZ, cl::render::WireState::Unknown,
              cl::render::WireState::Conflict}) {
          auto a = style.wire(state, false).color,
               b = baseline.wire(state, false).color;
          require(a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a,
                  "Accent changed signal palette");
        }
      }
    auto source = makeGate("AA_TOGGLE", 1), sink = makeGate("GA_LED", 2);
    sink->setGLcoords(12, 0);
    guiWire wire;
    wire.setIDs({1});
    wire.setGateResolver(
        [&](unsigned long id) { return id == 1 ? source.get() : sink.get(); });
    wire.addConnection(source.get(), source->getHotspotList().begin()->first);
    wire.addConnection(sink.get(), sink->getHotspotList().begin()->first);
    source->addConnection(source->getHotspotList().begin()->first,&wire);
    sink->addConnection(sink->getHotspotList().begin()->first,&wire);
    const std::vector<cl::render::Color> expected = {
        {0, 0, 0}, {1, 0, 0}, {0, 0.78f, 0}, {0.3f, 0.3f, 1}, {0, 1, 1}};
    const std::vector<StateType> states = {ZERO, ONE, HI_Z, UNKNOWN, CONFLICT};
    for (auto accent : {"Teal", "Blue", "Purple", "Orange", "Green", "Rose"}) {
      appearance.setAccentName(accent);
      for (size_t i = 0; i < states.size(); ++i) {
        wire.setSubState(1, states[i]);
        Capture capture;
        wire.drawToScene(capture, beforeLight);
        auto a = capture.color, b = expected[i];
        require(capture.drawn && a.r == b.r && a.g == b.g && a.b == b.b,
                "Original wire draw colors changed");
      }
    }
    for(bool dark:{false,true}) for(size_t i=0;i<states.size();++i) {
      auto style=cl::render::RenderStyle::screen(dark);
      wire.setSubState(1,states[i]);
      Capture net,led;wire.drawToScene(net,style);sink->drawToScene(led,style);
      auto wanted=expected[i];
      if(dark && states[i]==ZERO)wanted=style.circuitColor();
      if(dark && states[i]==ONE)wanted=style.wireOnColor();
      auto matches=[&](cl::render::Color c){return c.r==wanted.r && c.g==wanted.g && c.b==wanted.b;};
      require(net.drawn && matches(net.color),"Wire signal colors differ from the original state meanings");
      require(!led.colors.empty() && matches(led.colors.back()),"Connected LED color disagrees with its driving wire");
    }
    // Changing colors must not change the bus geometry/weight for a state.
    wire.setIDs({1,2,3,4,5,6,7,8});
    for(bool dark:{false,true})for(auto state:states) {
      wire.setState(std::vector<StateType>(8,state));
      auto baseline=cl::render::RenderStyle::screen(dark),custom=baseline;
      custom.colors["signal.low"]={.2f,.3f,.4f};custom.colors["signal.high"]={1,.5f,0};
      custom.colors["signal.floating"]={.2f,.8f,.3f};custom.colors["signal.unknown"]={.4f,.2f,1};custom.colors["signal.conflict"]={0,1,1};
      Capture original,themed;wire.drawToScene(original,baseline);wire.drawToScene(themed,custom);
      require(original.drawn && themed.drawn && original.width==themed.width,"Changing theme changes bus stroke width for the same state");
    }
    for(auto name:{"BA_DECODER_2x4","BE_DECODER_3x8","BI_DECODER_4x16","3x8 Decoder Chip"}) {
      const auto &def=gateLibrary().libraries.at(gateLibrary().gateNameToLibrary.at(name)).at(name);
      const auto outputs=std::count_if(def.hotspots.begin(),def.hotspots.end(),[](const auto &pin){return !pin.isInput;});
      auto decoder=makeGate(name);
      require(decoder->getCircles().size()==(std::string(name)=="3x8 Decoder Chip"?size_t(outputs):0),"Default decoder symbol does not match its output polarity");
      for(auto angle:{0,90,180,270}) {
        decoder->setGUIParam("angle",std::to_string(angle));
        decoder->setLogicParam("OUTPUT_POLARITY","HIGH");
        const auto pins=decoder->getHotspotList();const auto hash=decoder->geometryHash();
        require(decoder->getCircles().empty(),"Active-high decoder still has inversion bubbles");
        decoder->setLogicParam("OUTPUT_POLARITY","LOW");
        require(decoder->geometryHash()!=hash,"Polarity does not invalidate the overview geometry cache");
        require(decoder->getCircles().size()==size_t(outputs),"Active-low decoder does not have one bubble per output");
        const auto lowPins=decoder->getHotspotList();
        for(const auto &pin:pins)require(pin.second.x==lowPins.at(pin.first).x && pin.second.y==lowPins.at(pin.first).y,"Polarity moved a connection hotspot off its original grid");
        for(auto style:{beforeDark,beforeLight,cl::render::RenderStyle::print()}) {
          Capture captured;decoder->drawToScene(captured,style);
          require(captured.bubbles.size()==size_t(outputs),"Decoder inversion bubbles are missing from a rendering/export path");
        }
        for(const auto &bubble:decoder->getCircles()) {
          bool output=false;
          for(const auto &pin:def.hotspots)if(!pin.isInput && std::abs(pin.y-bubble.cy)<1e-5 && std::abs(pin.x-bubble.cx)<1)output=true;
          require(output,"Decoder bubble was added to an input or the body");
          for(size_t i=0;i+1<decoder->getVertices().size();i+=2) {
            const auto a=decoder->getVertices()[i],b=decoder->getVertices()[i+1];
            if(std::abs(a.y-bubble.cy)<1e-5 && std::abs(b.y-bubble.cy)<1e-5)
              require(!(std::min(a.x,b.x)<bubble.cx && std::max(a.x,b.x)>bubble.cx),"Output lead crosses through its inversion bubble");
          }
        }
        decoder->setLogicParam("OUTPUT_POLARITY","LOW");
        require(decoder->getCircles().size()==size_t(outputs),"Repeated updates accumulate decoder bubbles");
      }
    }
    auto preferences = appearance.editorSettings();
    preferences["fps"] = 75;
    preferences["autosaveMinutes"] = 4;
    preferences["sidebarNames"] = false;
    appearance.apply("dark", "Purple", preferences);
    {
      Appearance restarted;
      require(restarted.mode() == "dark" &&
                  restarted.accentName() == "Purple" &&
                  !restarted.editorSettings()["sidebarNames"].toBool() &&
                  restarted.editorSettings()["fps"].toInt() == 75,
              "Preferences did not persist");
    }
    appearance.setMode("system");
    require(appearance.mode() == "system", "System mode missing");
    cl::CircuitFile file;
    file.pages.push_back({});
    file.pages[0].gates.push_back({"1", "AA_AND2", {0, 0}, 0, {}});
    require(cl::readCircuitFile(cl::writeCircuitFile(file)) == file,
            "Circuit roundtrip failed");
    bool finished = false;
    TimeType currentTime = 0;
    unsigned long wanted = 1;
    Simulation simulation;
    QEventLoop loop;
    simulation.onFrame = [&](auto frame) {
      if (frame.generation != wanted)
        return;
      require(frame.error.empty(), "Simulation failed");
      currentTime = frame.time;
      finished = true;
      loop.quit();
    };
    simulation.submit(file, 1);
    simulation.step();
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    require(finished, "Simulation timed out");
    auto priorTime = currentTime;
    require(priorTime > 0, "Simulation did not advance");
    file.pages[0].gates.push_back({"2", "AA_TOGGLE", {10, 0}, 0, {}});
    DocumentIds beforeDelete(file);
    finished = false;
    wanted = 2;
    simulation.submit(file, wanted);
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    require(finished && currentTime == priorTime,
            "Adding a component restarted simulation");
    file.pages[0].gates.erase(file.pages[0].gates.begin());
    DocumentIds afterDelete(file);
    require(beforeDelete.gates.at("2") == afterDelete.gates.at("2"),
            "Deleting a component changed another gate's identity");
    require(afterDelete.gateUuids.at(beforeDelete.gates.at("2")) == "2" &&
                !afterDelete.gateUuids.count(beforeDelete.gates.at("1")),
            "Reverse gate lookup retained a deleted gate or lost a surviving gate");
    finished = false;
    wanted = 3;
    simulation.submit(file, wanted);
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    require(finished && currentTime == priorTime,
            "Deleting a component restarted simulation");
    finished = false;
    wanted = 4;
    simulation.submit(file, wanted, true);
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    require(finished && currentTime == 0,
            "Opening a new document did not reset simulation");
    std::cout << "All gate definitions, accent isolation, file roundtrip and "
                 "worker smoke tests passed\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
