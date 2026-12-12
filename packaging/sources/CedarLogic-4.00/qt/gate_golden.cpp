#include "SharedModel.h"
#include "render/SkiaProbe.h"
#include "render/Scene.h"
#include "render/RenderStyle.h"
#include <QGuiApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
int main(int argc,char **argv) {
  QTemporaryDir config;qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
  QGuiApplication app(argc,argv);if(argc!=2)return 2;
  gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
  cl::render::setFontSearchDir((std::string(CEDAR_SOURCE_RES)+"/").c_str());
  QFile file(argv[1]);if(!file.open(QIODevice::WriteOnly))return 3;
  for(const auto &library:gateLibrary().libraries)for(const auto &entry:library.second) {
    guiWire wire;wire.setIDs({1});wire.setState({HI_Z});
    auto gate=makeGate(entry.first);
    if(gate->getGUIType()=="LED")gate->addConnection("N_in0",&wire);
    for(int dark=0;dark<2;++dark)for(auto angle:{"0","37","90","180","270"}) {
      gate->setGUIParam("angle",angle);gate->setGLcoords(0,0);
      for(int state=0;state<(gate->getGUIType()=="LED"?5:1);++state) {
        wire.setState({StateType(state)});
        QByteArray pixels(256*256*3,0);
        auto render=[&] {
          return cl::render::skiaRenderToRGB(256,256,[&](auto &scene) {
            cl::render::Transform t;t.a=12;t.d=-12;t.e=t.f=128;scene.setViewport(t);
            gate->drawToScene(scene,cl::render::RenderStyle::screen(dark));
          },reinterpret_cast<unsigned char *>(pixels.data()),cl::render::RenderStyle::screen(dark).background(),1.0f);
        };
        if(!render())return 4;
        auto first=QCryptographicHash::hash(pixels,QCryptographicHash::Sha256).toHex();
        if(!render()||QCryptographicHash::hash(pixels,QCryptographicHash::Sha256).toHex()!=first)return 5;
        gate->calcBBox();
        if(!render()||QCryptographicHash::hash(pixels,QCryptographicHash::Sha256).toHex()!=first)return 6;
        file.write(QByteArray::fromStdString(entry.first)+","+angle+","+QByteArray::number(dark)+","+QByteArray::number(state)+","+first+"\n");
      }
    }
  }
  std::cout<<"All library symbols, rotations, themes and LED states: warm/cold pixels match\n";
}
