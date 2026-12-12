#include <doctest/doctest.h>
#include "logic_circuit.h"
#include <atomic>
#include <stdexcept>

TEST_CASE("net workers adapt between serial and parallel jobs without losing work") {
    LogicParallel pool;
    std::vector<unsigned> output(10000);
    for (int pass=0; pass<100; ++pass) {
        unsigned requested = 1 + pass%4;
        unsigned used = pool.run(output.size(),requested,[&](size_t i) { output[i] = unsigned(i)+pass; });
        CHECK(used >= 1); CHECK(used <= requested);
        for (size_t i=0; i<output.size(); ++i) REQUIRE(output[i] == i+pass);
    }
    CHECK(pool.run(0,4,[](size_t) { FAIL("empty job executed"); }) == 1);
    CHECK(pool.run(1,4,[](size_t i) { CHECK(i == 0); }) == 1);
}

TEST_CASE("net worker exceptions join the batch and permit recovery") {
    LogicParallel pool;
    CHECK_THROWS_AS(pool.run(128,4,[](size_t i) {
        if (i == 1 || i == 2 || i == 3) throw std::runtime_error("worker failure");
    }), std::runtime_error);
    CHECK_THROWS_AS(pool.run(128,4,[](size_t i) {
        if (i == 0) throw std::runtime_error("owner failure");
    }), std::runtime_error);
    std::atomic<unsigned> completed(0);
    pool.run(128,4,[&](size_t) { ++completed; });
    CHECK(completed == 128);
    for (int i=0; i<30; ++i) {
        LogicParallel shortLived;
        shortLived.run(8,4,[](size_t) {});
    }
}

namespace {
struct Snapshot {
    std::vector<StateType> states;
    std::set<IDType> changed;
    bool operator==(const Snapshot &b) const { return states==b.states && changed==b.changed; }
};
class ResolutionCircuit : public Circuit {
public:
    void addInactiveDrivers(IDType id, unsigned count) {
        auto wire=getWire(id);
        for (unsigned i=0; i<count; ++i) {
            wire->connectInput(1000000+i,"OUT");
            wire->setInputState(1000000+i,"OUT",HI_Z);
        }
    }
};
std::vector<Snapshot> largeCircuitRun(unsigned threads, unsigned &peak, bool heavy=false) {
    ResolutionCircuit c;
    c.setMaxSimulationThreads(threads);
    std::vector<IDType> wires, drivers, junctions;
    {
    Circuit::TopologyEdit edit(c);
    for (int group=0; group<64; ++group) {
        auto j=c.newJunction(); junctions.push_back(j);
        auto driver=c.newGate("DRIVER"); drivers.push_back(driver);
        c.setGateParameter(driver,"OUTPUT_BITS","1");
        c.setGateParameter(driver,"OUTPUT_NUM","0");
        for (int i=0; i<(heavy ? 1 : 512); ++i) {
            auto wire=c.newWire(); wires.push_back(wire);
            c.connectJunction(j,wire);
            if (!i) c.connectGateOutput(driver,"OUT_0",wire);
            if (heavy) c.addInactiveDrivers(wire,1024);
        }
    }
    }
    std::vector<Snapshot> result;
    peak=1;
    for (int tick=0; tick<16; ++tick) {
        if (tick%3 == 0)
            for (size_t i=0; i<drivers.size(); ++i)
                c.setGateParameter(drivers[i],"OUTPUT_NUM",std::to_string((tick+i)%2));
        // Exercise warm topology, split/merge invalidation, idle batches, and
        // switching a previously parallel circuit back to one active thread.
        if (tick==5) c.setJunctionState(junctions[0],false);
        if (tick==8) c.setJunctionState(junctions[0],true);
        if (tick==12) c.setMaxSimulationThreads(1);
        Snapshot frame;
        c.step(&frame.changed);
        peak=std::max(peak,c.getLastResolutionThreads());
        if (tick>=12) CHECK(c.getLastResolutionThreads()==1);
        for (auto wire : wires) frame.states.push_back(c.getWireState(wire));
        result.push_back(std::move(frame));
    }
    return result;
}
}

TEST_CASE("adaptive net resolution matches serial states and notifications") {
    unsigned serialPeak=0, autoPeak=0;
    auto serial=largeCircuitRun(1,serialPeak);
    auto adaptive=largeCircuitRun(0,autoPeak);
    CHECK(serial==adaptive);
    CHECK(serialPeak==1);
    CHECK(autoPeak==1); // Many passive wires alone must not wake helpers.
}

TEST_CASE("heavy driving-input reductions use helpers and match serial results") {
    unsigned serialPeak=0, autoPeak=0;
    auto serial=largeCircuitRun(1,serialPeak,true);
    auto adaptive=largeCircuitRun(0,autoPeak,true);
    CHECK(serial==adaptive);
    CHECK(serialPeak==1);
    if (std::thread::hardware_concurrency()>=2) CHECK(autoPeak>=2);
    if (std::thread::hardware_concurrency()>=4) CHECK(autoPeak==4);
}
