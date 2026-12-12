#include "Simulation.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QEvent>
#include <QTimer>
#include <chrono>
#include <thread>
#include <iostream>
#include <stdexcept>
static void check(bool value,const char *message) { if(!value)throw std::runtime_error(message); }
static cl::CircuitFile chain(int n,bool clock=false) {
  cl::CircuitFile file;file.pages.push_back({});auto &p=file.pages[0];
  p.gates.push_back({"protocol-driver",clock?"BB_CLOCK":"AA_TOGGLE",{},0,clock?std::vector<cl::Param>{{"HALF_CYCLE","1",false}}:std::vector<cl::Param>{}});
  for(int i=0;i<n;++i)p.gates.push_back({"protocol-led"+std::to_string(i),"GA_LED",{double(i*3),0},0,{}});
  for(int i=0;i<=n;++i) {
    cl::WireInstance w;w.ids={"protocol-wire"+std::to_string(i)};
    cl::WireSegment s;s.id=std::to_string(i);
    if(!i)s.connects.push_back({"protocol-driver",clock?"CLK":"OUT_0"});
    if(i<n)s.connects.push_back({"protocol-led"+std::to_string(i),"N_in0"});
    if(i)s.connects.push_back({"protocol-led"+std::to_string(i-1),"N_in1"});
    w.segments.push_back(s);p.wires.push_back(w);
  }
  return file;
}
struct Receiver {
  SimulationFrame latest;std::map<IDType,StateType> states;int calls=0;
  void accept(const SimulationFrame &f) {
    latest=f;++calls;
    if(f.fullState)states=f.wires;else for(auto w:f.wires)states[w.first]=w.second;
  }
  void wait(const std::function<bool()> &condition) {
    QEventLoop loop;QTimer poll,timeout;poll.setInterval(1);timeout.setSingleShot(true);
    QObject::connect(&poll,&QTimer::timeout,[&] { if(!latest.error.empty()||condition())loop.quit(); });
    QObject::connect(&timeout,&QTimer::timeout,&loop,&QEventLoop::quit);
    poll.start();timeout.start(20000);if(!condition())loop.exec();
    check(latest.error.empty()&&condition(),"simulation protocol timed out or failed");
  }
};
static void selectiveRecording() {
  Simulation worker;Receiver receiver;worker.onFrame=[&](auto &f){receiver.accept(f);};
  auto file=chain(2000);DocumentIds ids(file);
  worker.submit(file,1,true);worker.step(4);
  receiver.wait([&]{return receiver.latest.generation==1&&receiver.latest.time>=4;});
  check(receiver.latest.fullState&&receiver.states.size()==2001,"initial full snapshot missing");
  auto time=receiver.latest.time;worker.step(1000);
  receiver.wait([&]{return receiver.latest.time>=time+1000;});
  check(receiver.latest.wires.empty()&&receiver.latest.samples.empty(),"unchanged/unwatched circuit still sends full data");
  std::set<IDType> watched={ids.wires.at("protocol-wire0"),ids.wires.at("protocol-wire2000")};
  worker.setTraceWires(watched,1);
  receiver.wait([&]{return receiver.latest.traceRevision==1;});
  check(receiver.latest.samples.size()==1,"paused subscription did not capture initial state");
  time=receiver.latest.time;worker.step(1000);receiver.wait([&]{return receiver.latest.time>=time+1000;});
  check(receiver.latest.samples.size()==256,"selected history is not bounded to 256 steps");
  for(auto &sample:receiver.latest.samples)check(sample.size()==2,"unselected wires captured");
  time=receiver.latest.time;worker.setGateParameter(ids.gates.at("protocol-driver"),"OUTPUT_NUM","1");worker.step(3);
  receiver.wait([&]{return receiver.latest.time>=time+3;});
  check(receiver.latest.wires.size()==2001,"changed connected net did not arrive as deltas");
  for(auto w:receiver.states)check(w.second==ONE,"delta receiver lost a net state");
  check(receiver.latest.samples.size()==3,"per-step selected samples were lost");
  // DRIVER outputs intentionally have zero delay in the existing engine.
  for(auto &sample:receiver.latest.samples)for(auto state:sample)check(state.second==ONE,"immediate driver timing changed");
  worker.setTraceWires({},2);receiver.wait([&]{return receiver.latest.traceRevision==2;});
  time=receiver.latest.time;worker.step(1000);receiver.wait([&]{return receiver.latest.time>=time+1000;});
  check(receiver.latest.samples.empty()&&receiver.latest.wires.empty(),"unsubscribe retained samples or unchanged wire payload");
  worker.submit(chain(1),2,true);receiver.wait([&]{return receiver.latest.generation==2;});
  check(receiver.latest.fullState&&receiver.states.size()==2,"document replacement retained deleted wire states");
  worker.submit(chain(2),3);receiver.wait([&]{return receiver.latest.generation==3;});
  check(receiver.latest.fullState&&receiver.states.size()==3,"structural edit did not resynchronize full state");
  std::cout<<"Selective recording, bounded histories, deltas, edge timing, unsubscribe and generations passed\n";
}
static void blockedConsumer() {
  Simulation worker;Receiver receiver;worker.onFrame=[&](auto &f){receiver.accept(f);};
  auto file=chain(1,true);DocumentIds ids(file);auto wire=ids.wires.at("protocol-wire0");
  worker.setTraceWires({wire},1);worker.submit(file,1,true);worker.step(4);
  receiver.wait([&]{return receiver.latest.generation==1&&receiver.latest.time>=4;});
  auto time=receiver.latest.time;receiver.calls=0;
  worker.setInterval(1);worker.setRunning(true);
  // Deliberately stall the GUI without pumping its event queue.
  std::this_thread::sleep_for(std::chrono::milliseconds(150));
  worker.setRunning(false);
  QCoreApplication::sendPostedEvents(&worker,QEvent::MetaCall);
  check(receiver.calls==1,"display backlog contains more than one pending delivery");
  check(receiver.latest.time>=time+3,"simulation stopped progressing while display was blocked");
  check(receiver.latest.samples.size()>=3&&receiver.latest.samples.size()<=256,"backpressure lost selected history or exceeded its limit");
  bool edge=false;for(size_t i=1;i<receiver.latest.samples.size();++i)
    if(receiver.latest.samples[i].at(wire)!=receiver.latest.samples[i-1].at(wire))edge=true;
  check(edge,"selected clock transitions disappeared during coalescing");
  check(receiver.states.at(wire)==receiver.latest.samples.back().at(wire),"coalesced final state does not match last scope sample");
  std::cout<<"Blocked consumer: one delivery, continued simulation and ordered selected history passed\n";
}
int main(int argc,char **argv) {
  QCoreApplication app(argc,argv);
  try {
    gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
    selectiveRecording();blockedConsumer();
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
