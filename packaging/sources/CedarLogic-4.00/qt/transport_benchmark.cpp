#include "Simulation.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>
#include <chrono>
#include <iostream>
#include <stdexcept>
int main(int argc,char **argv) {
  QTemporaryDir config;qputenv("XDG_CONFIG_HOME",config.path().toUtf8());QCoreApplication app(argc,argv);
  try {
    gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
    cl::CircuitFile file;file.pages.push_back({});auto &p=file.pages[0];const int count=5000;
    p.gates.push_back({"bench-driver","AA_TOGGLE",{},0,{}});
    for(int i=0;i<count;++i)p.gates.push_back({"bench-led"+std::to_string(i),"GA_LED",{double(i*3),0},0,{}});
    for(int i=0;i<=count;++i){cl::WireInstance w;w.ids={"bench-wire"+std::to_string(i)};cl::WireSegment s;s.id=std::to_string(i);
      if(!i)s.connects.push_back({"bench-driver","OUT_0"});
      if(i<count)s.connects.push_back({"bench-led"+std::to_string(i),"N_in0"});
      if(i)s.connects.push_back({"bench-led"+std::to_string(i-1),"N_in1"});
      w.segments.push_back(s);p.wires.push_back(w);
    }
    TimeType time=0;size_t wireCount=0,samples=0;unsigned long epoch=0;std::string error;
    Simulation worker;worker.onFrame=[&](const SimulationFrame &frame){
      time=frame.time;error=frame.error;wireCount=frame.wires.size();samples=0;
      for(const auto &sample:frame.samples)samples+=sample.size();
#ifdef CEDAR_SELECTIVE_TRACES
      epoch=frame.traceRevision;
#endif
    };
    auto wait=[&](const std::function<bool()> &done){QEventLoop loop;QTimer poll,limit;poll.setInterval(1);limit.setSingleShot(true);
      QObject::connect(&poll,&QTimer::timeout,[&]{if(done()||!error.empty())loop.quit();});
      QObject::connect(&limit,&QTimer::timeout,&loop,&QEventLoop::quit);poll.start();limit.start(30000);if(!done())loop.exec();
      if(!done()||!error.empty())throw std::runtime_error("transport benchmark failed");
    };
    worker.submit(file,1,true);worker.step(4);wait([&]{return time>=4;});
    bool watched=argc>1 && std::string(argv[1])=="watched";
#ifdef CEDAR_SELECTIVE_TRACES
    if(watched){DocumentIds ids(file);worker.setTraceWires({ids.wires.at("bench-wire0")},1);wait([&]{return epoch==1;});}
#endif
    auto target=time+1000;auto start=std::chrono::steady_clock::now();worker.step(1000);wait([&]{return time>=target;});
    std::cout<<"mode,elapsed_ms,wire_payload,history_entries\n"<<(watched?"watched":"unwatched")<<','
      <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<','<<wireCount<<','<<samples<<'\n';
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
