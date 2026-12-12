#pragma once
#include "Scene.h"
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
namespace cl { namespace render { namespace segments {
using Polygon = std::vector<Point>;
inline Polygon bar(float ax,float ay,float bx,float by,float width=.22f) {
  const float len=std::hypot(bx-ax,by-ay),ux=(bx-ax)/len,uy=(by-ay)/len;
  const float vx=-uy*width/2,vy=ux*width/2,t=std::min(width/2,len/4);
  return {{ax,ay},{ax+ux*t+vx,ay+uy*t+vy},{bx-ux*t+vx,by-uy*t+vy},
          {bx,by},{bx-ux*t-vx,by-uy*t-vy},{ax+ux*t-vx,ay+uy*t-vy}};
}
inline const std::array<Polygon,7>& seven() {
  static const std::array<Polygon,7> p={{bar(-1.12f,2.88f,1.12f,2.88f),bar(1.23f,2.71f,1.23f,.17f),
    bar(1.23f,-.17f,1.23f,-2.71f),bar(-1.12f,-2.88f,1.12f,-2.88f),bar(-1.23f,-.17f,-1.23f,-2.71f),
    bar(-1.23f,2.71f,-1.23f,.17f),bar(-1.12f,0,1.12f,0)}};
  return p;
}
inline const std::array<Polygon,16>& sixteen() {
  static const std::array<Polygon,16> p={{bar(-1.45f,3.7f,-.07f,3.7f),bar(.07f,3.7f,1.45f,3.7f),
    bar(1.55f,3.52f,1.55f,.18f),bar(1.55f,-.18f,1.55f,-3.52f),bar(-1.45f,-3.7f,-.07f,-3.7f),
    bar(.07f,-3.7f,1.45f,-3.7f),bar(-1.55f,-.18f,-1.55f,-3.52f),bar(-1.55f,3.52f,-1.55f,.18f),
    bar(-1.45f,0,-.07f,0),bar(.07f,0,1.45f,0),bar(-1.37f,3.38f,-.14f,.22f,.18f),
    bar(0,3.38f,0,.22f,.18f),bar(.14f,.22f,1.37f,3.38f,.18f),
    bar(-1.37f,-3.38f,-.14f,-.22f,.18f),bar(0,-.22f,0,-3.38f,.18f),
    bar(.14f,-.22f,1.37f,-3.38f,.18f)}};
  return p;
}
}}}
