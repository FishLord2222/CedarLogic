#include "Appearance.h"
#include "Editor.h"
#include "render/SkiaProbe.h"
#include "render/Scene.h"
#include <QApplication>
#include <QTemporaryDir>
#include <QEventLoop>
#include <QTimer>
#include <iostream>
#include <stdexcept>
static void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}
static void waitFor(const std::function<bool()> &ready) {
  QEventLoop loop;QTimer timer,limit;timer.setInterval(1);limit.setSingleShot(true);
  QObject::connect(&timer,&QTimer::timeout,[&]{if(ready())loop.quit();});
  QObject::connect(&limit,&QTimer::timeout,&loop,&QEventLoop::quit);
  timer.start();limit.start(15000);if(!ready())loop.exec();check(ready(),"editor display test timed out");
}
static QByteArray pixels(Editor &editor,const cl::render::RenderStyle &style,QRectF view,bool cull) {
  QByteArray image(640*480*3,0);
  check(cl::render::skiaRenderToRGB(640,480,[&](auto &scene) {
    cl::render::Transform t;t.a=640/view.width();t.d=-480/view.height();
    t.e=-view.left()*t.a;t.f=-view.bottom()*t.d;scene.setViewport(t);
    auto padded=view.adjusted(-1,-1,1,1);editor.draw(scene,style,cull?&padded:nullptr);
  },reinterpret_cast<unsigned char *>(image.data()),style.background(),1),"render failed");
  return image;
}
void testSegmentDisplays(Appearance& theme);
void testCharacterRom(Appearance& theme);
void testConnectionLayouts(Appearance& theme);
void testChipBuses(Appearance& theme);
void testComparatorSideConnections(Appearance& theme);
int main(int argc,char **argv) {
  QTemporaryDir config;qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
  QApplication app(argc,argv);
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,config.path());
  try {
    gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
    cl::render::setFontSearchDir((std::string(CEDAR_SOURCE_RES)+"/").c_str());
    Appearance theme;
    testSegmentDisplays(theme);
    testCharacterRom(theme);
    testConnectionLayouts(theme);
    testChipBuses(theme);
    testComparatorSideConnections(theme);
    {
    Editor editor(&theme);
    editor.edit("Culling fixtures",[](auto &file) {
      file.pages.resize(1);auto &page=file.pages[0];page.gates.clear();page.wires.clear();int i=0;
      for(auto &library:gateLibrary().libraries)for(auto &entry:library.second) {
        for(int angle:{0,37,90,180,270}) {
          page.gates.push_back({"cull-"+std::to_string(i),entry.first,{double((i%12)*22-30),double((i/12)*18-20)},double(angle),{}});++i;
        }
      }
      page.gates.push_back({"long-label","AA_LABEL",{-50,0},37,{{"LABEL_TEXT","A very long label reaching into the viewport",true}}});
      cl::WireInstance wire;wire.ids={"crossing-wire"};cl::WireSegment s;s.id="1";s.begin={-200,0};s.end={400,0};wire.segments={s};page.wires={wire};
    });
    for(bool dark:{false,true})for(auto view:{QRectF(-10,-10,40,30),QRectF(30,30,40,30),QRectF(100,100,40,30),QRectF(-70,-20,70,40)}) {
      auto style=cl::render::RenderStyle::screen(dark);
      check(pixels(editor,style,view,false)==pixels(editor,style,view,true),"viewport culling clipped painted content");
    }
    // Moving/undoing geometry must invalidate both the paint index and bounds.
    auto original=editor.bounds();editor.selectAll();editor.startMove();editor.moveSelected({17,-13});editor.finishMove();
    check(editor.bounds()!=original,"geometry edit left cached circuit bounds stale");
    editor.undo();check(editor.bounds()==original,"undo did not restore circuit bounds");
    editor.redo();check(editor.bounds()!=original,"redo did not update circuit bounds");
    for(bool dark:{false,true}) {
      auto style=cl::render::RenderStyle::screen(dark);QRectF view(-30,-20,80,60);
      check(pixels(editor,style,view,false)==pixels(editor,style,view,true),"moved geometry escaped culling bounds");
    }
    }
    Editor scopes(&theme);
    scopes.edit("Scope fixtures",[](auto &file) {
      file.pages.resize(1);auto &p=file.pages[0];p.gates={{"scope-driver","AA_TOGGLE",{},0,{}}};p.wires.clear();
      for(int i=0;i<2;++i){cl::WireInstance w;w.ids={"scope-wire"+std::to_string(i)};cl::WireSegment s;s.id=std::to_string(i);s.begin={0,double(i)};s.end={10,double(i)};if(!i)s.connects={{"scope-driver","OUT_0"}};w.segments={s};p.wires.push_back(w);}
    });
    auto advance=[&](int steps){auto time=scopes.simulationTime();scopes.step(steps);waitFor([&]{return scopes.simulationTime()>=time+steps;});};
    advance(4);int visual=0;auto connection=QObject::connect(&scopes,&Editor::visualStateChanged,[&](QRectF){++visual;});
    advance(1000);check(visual==0,"static simulation invalidates the circuit image");
    auto feeds=scopes.availableSignals();check(feeds.size()==2,"scope fixture has wrong feeds");
    scopes.addScopeFeed(feeds[0]);waitFor([&]{return !scopes.traces()[0].toMap()["values"].toList().isEmpty();});
    advance(1000);auto old=scopes.traces()[0].toMap()["values"].toList();check(old.size()==256,"selected history not bounded");
    scopes.addScopeFeed(feeds[1]);waitFor([&]{return !scopes.traces()[1].toMap()["values"].toList().isEmpty();});
    check(scopes.traces()[0].toMap()["values"].toList()==old,"adding a feed discarded existing history");
    scopes.setScopePaused(true);auto frozen=scopes.traces();advance(1000);check(scopes.traces()==frozen,"frozen scope changed");
    scopes.setScopePaused(false);advance(3);check(!scopes.traces()[0].toMap()["values"].toList().isEmpty(),"scope did not resume");
    scopes.removeScopeFeed(1);scopes.removeScopeFeed(0);check(scopes.traces().isEmpty(),"removed traces retained visible history");
    QObject::disconnect(connection);
    std::cout<<"Viewport pixels, rotations, labels, crossing wires, move/undo bounds, static frames and scope subscriptions passed\n";
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
