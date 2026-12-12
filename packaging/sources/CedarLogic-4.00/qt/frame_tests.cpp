#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "SimulationFrame.h"

TEST_CASE("coalesced deltas preserve initial full state and newest wire values") {
  SimulationFrame a;a.generation=1;a.fullState=true;a.wires={{1,ZERO},{2,ONE}};
  SimulationFrame b;b.generation=1;b.time=4;b.wires={{1,ONE}};
  mergeSimulationFrames(a,b);
  CHECK(a.fullState);CHECK(a.wires.at(1)==ONE);CHECK(a.wires.at(2)==ONE);CHECK(a.time==4);
  b.generation=2;b.wires={{7,HI_Z}};b.fullState=true;
  mergeSimulationFrames(a,b);
  CHECK(a.generation==2);CHECK(a.wires.size()==1);CHECK(a.wires.count(7)==1);
}
TEST_CASE("backpressure retains control notifications and memory reset ordering") {
  SimulationFrame a;a.generation=1;a.params={{3,"Address:1","7"},{3,"PAUSE_SIM","true"},{4,"CURRENT_VALUE","1"}};
  SimulationFrame b;b.generation=1;b.params={{3,"MemoryReset","true"},{3,"Address:2","8"},{4,"CURRENT_VALUE","2"}};
  mergeSimulationFrames(a,b);
  REQUIRE(a.params.size()==4);CHECK(a.params.front().name=="MemoryReset");
  for (auto p:a.params) { CHECK(p.name!="Address:1"); if(p.name=="CURRENT_VALUE")CHECK(p.value=="2"); }
  SimulationFrame c;c.generation=1;c.error="simulation error";
  mergeSimulationFrames(a,c);mergeSimulationFrames(a,SimulationFrame{1});
  CHECK(a.error=="simulation error");
  bool pause=false;for(auto p:a.params)if(p.name=="PAUSE_SIM")pause=true;CHECK(pause);
}
TEST_CASE("history is bounded and does not mix subscription epochs") {
  SimulationFrame a;a.generation=1;a.traceRevision=1;
  for(int i=0;i<1000;++i) {
    SimulationFrame b;b.generation=1;b.traceRevision=1;b.samples.push_back({{9,StateType(i%2)}});
    mergeSimulationFrames(a,std::move(b));
  }
  REQUIRE(a.samples.size()==256);CHECK(a.samples.back().at(9)==ONE);
  SimulationFrame b;b.generation=1;b.traceRevision=2;b.samples={{{4,HI_Z}}};
  mergeSimulationFrames(a,std::move(b));
  REQUIRE(a.samples.size()==1);CHECK(a.samples[0].count(9)==0);CHECK(a.samples[0].at(4)==HI_Z);
}
