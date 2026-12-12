#include "guiSegmentDisplay.h"
#include "render/SegmentGeometry.h"
#include "guiWire.h"
#include "render/Scene.h"
#include "render/RenderStyle.h"
#include "render/SkiaProbe.h"
#include <array>
#include <algorithm>
#include <cmath>

namespace {
using namespace cl::render;
using namespace cl::render::segments;
const std::array<std::string,17> pins={{"IN_0","IN_1","IN_2","IN_3","IN_4","IN_5","IN_6","IN_7","IN_8","IN_9","IN_10","IN_11","IN_12","IN_13","IN_14","IN_15","IN_16"}};
const char* names7[]={"A","B","C","D","E","F","G","DP"};
const char* names16[]={"A1","A2","B","C","D1","D2","E","F","G1","G2","H","J","K","L","M","N","DP"};
Color dim(Color bg,Color on) {return Color(bg.r*.86f+on.r*.14f,bg.g*.86f+on.g*.14f,bg.b*.86f+on.b*.14f);}
}
bool guiGateSEGMENT_DISPLAY::busLayout() const {auto p=gparams.find("PIN_LAYOUT");return p!=gparams.end() && p->second=="BUS";}
int guiGateSEGMENT_DISPLAY::segmentCount() const {
  auto found=gparams.find("SEGMENT_COUNT");
  return found!=gparams.end() && found->second=="16"?16:7;
}
bool guiGateSEGMENT_DISPLAY::activeLow() const {
  const auto mode=gparams.find("ACTIVE_POLARITY");
  return mode!=gparams.end() && mode->second=="LOW";
}
unsigned long long guiGateSEGMENT_DISPLAY::appearanceHash() const {
  auto hash=guiGate::appearanceHash();const bool bus=busLayout();
  auto shared=connections.find("IN");
  for(int i=0;i<=segmentCount();++i) {
    auto wire=bus&&(i<segmentCount() || segmentCount()==7)?shared:connections.find(pins[i]);unsigned state=0;
    if(wire!=connections.end() && wire->second){const auto& values=wire->second->getState();const size_t bit=bus&&(i<segmentCount() || segmentCount()==7)?i:0;state=1+unsigned(bit<values.size()?values[bit]:HI_Z);}
    hash=(hash^state)*1099511628211ULL;
  }
  return hash;
}
void guiGateSEGMENT_DISPLAY::drawToScene(cl::render::Scene& scene,const cl::render::RenderStyle& style) {
  using namespace cl::render;
  guiGate::drawToScene(scene,style);
  const int count=segmentCount();
  const bool low=activeLow(),bus=busLayout();
  const auto shared=connections.find("IN");
  const Color on=style.customColor("signal.displayOn",Color(1,0,0));
  const Color off=dim(style.background(),on);
  auto color=[&](int i) {
    auto wire=bus&&(i<segmentCount() || segmentCount()==7)?shared:connections.find(pins[i]);
    const size_t bit=bus&&(i<segmentCount() || segmentCount()==7)?i:0;
    if(wire==connections.end() || !wire->second || wire->second->getState().size()<=bit)return off;
    switch(wire->second->getState()[bit]) {
      case ONE:return low?off:on;
      case UNKNOWN:return style.customColor("signal.displayUnknown",style.unknownColor());
      case CONFLICT:return style.wire(WireState::Conflict,false).color;
      case HI_Z:return style.wire(WireState::HiZ,false).color;
      case ZERO:return low?on:off;
      default:return off;
    }
  };
  Transform t;t.a=mModel[0];t.b=mModel[1];t.c=mModel[4];t.d=mModel[5];t.e=mModel[12];t.f=mModel[13];
  scene.pushTransform(t);
  const Stroke outline(style.circuitColor(),.45f);
  for(int i=0;i<count;++i) {
    const auto& polygon=count==16?sixteen()[i]:seven()[i];
    if(style.showLiveState)scene.fillPolygon(polygon.data(),polygon.size(),color(i));
    else scene.polyline(polygon.data(),polygon.size(),outline,true);
  }
  const Point dot(count==16?2.1f:1.8f,count==16?-3.7f:-2.88f);
  const float dotRadius=count==16?.17f:.16f;
  if(style.showLiveState)scene.fillCircle(dot,dotRadius,color(count));
  else scene.strokeCircle(dot,dotRadius,outline);
  scene.popTransform();
  // Text stays upright and follows its physical pin through every rotation.
  const Color label=style.customColor("canvas.label",style.circuitColor());
  auto caption=[&](float x,float y,const char* text,float height) {
    const float w=measuredTextWidth(text,height),h=measuredTextHeight(height);
    const float wx=t.a*x+t.c*y+t.e,wy=t.b*x+t.d*y+t.f;
    scene.text(Point(wx-w/2,wy+h/2),text,height,label);
  };
  if(bus){caption(count==16?-2.3f:-1.85f,0,"SEG",.35f);if(count==16)caption(2.35f,-3,"DP",.4f);return;}
  for(int i=0;i<=count;++i) {
    const bool right=count==16 && i>=9;
    const float y=count==16?4-float(right?i-9:i):3.5f-i;
    caption(count==16?(right?2.35f:-2.35f):-1.85f,y,count==16?names16[i]:names7[i],.4f);
  }
}
