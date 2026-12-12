#include <doctest/doctest.h>
#include "logic_circuit.h"
#include <random>
#include <stdexcept>

namespace {
void settleCacheTest(Circuit &c, int steps = 4) {
    for (int i=0; i<steps; ++i) { ID_SET<IDType> changed; c.step(&changed); }
}
}

TEST_CASE("connectivity matches independent graph traversal during random edits") {
    // Independent model includes junction multiplicity, toggles, deletion and
    // explicit ID reuse. Repeated lookups exercise both cold and warm caches.
    Circuit c;
    bool batched = false;
    SUBCASE("individual edits") {}
    SUBCASE("batched edits") { batched = true; }
    const int nw = 24, nj = 12;
    bool live[nw]; bool enabled[nj]; int edges[nj][nw] = {};
    for (int w=0; w<nw; ++w) { c.newWire(w); live[w]=true; }
    for (int j=0; j<nj; ++j) { c.newJunction(j); enabled[j]=true; }
    std::mt19937 rng(0xceda);
    for (int iteration=0; iteration<1200; ++iteration) {
        std::unique_ptr<Circuit::TopologyEdit> edit;
        if (batched) edit.reset(new Circuit::TopologyEdit(c));
        int w = rng()%nw, j = rng()%nj;
        switch (rng()%6) {
        case 0: case 1:
            if (live[w]) { c.connectJunction(j,w); ++edges[j][w]; }
            break;
        case 2:
            if (live[w] && edges[j][w]) { c.disconnectJunction(j,w); --edges[j][w]; }
            break;
        case 3:
            enabled[j]=!enabled[j]; c.setJunctionState(j,enabled[j]); break;
        case 4:
            if (live[w]) {
                c.deleteWire(w); live[w]=false;
                for (int k=0; k<nj; ++k) edges[k][w]=0;
            } else { c.newWire(w); live[w]=true; }
            break;
        case 5:
            c.deleteJunction(j); c.newJunction(j); enabled[j]=true;
            for (int k=0; k<nw; ++k) edges[j][k]=0;
            break;
        }
        edit.reset();
        for (int root=0; root<nw; ++root) {
            std::set<IDType> expected;
            if (live[root]) expected.insert(root);
            bool changed=true;
            while (changed) {
                changed=false;
                for (int k=0; k<nj; ++k) {
                    if (!enabled[k]) continue;
                    bool touches=false;
                    for (auto id : expected) if (edges[k][id]) touches=true;
                    if (touches) for (int id=0; id<nw; ++id)
                        if (live[id] && edges[k][id] && expected.insert(id).second) changed=true;
                }
            }
            INFO("iteration=" << iteration << " root=" << root);
            CHECK(c.getJunctionGroupIDs(root) == expected);
            CHECK(c.getJunctionGroupIDs(root) == expected);
            CHECK(c.getJunctionGroup(root).size() == expected.size());
        }
        c.refreshWireStates();
        settleCacheTest(c,1);
    }
}

TEST_CASE("nested and interrupted topology batches refresh without advancing time") {
    Circuit c;
    auto a=c.newWire(), b=c.newWire(), j=c.newJunction();
    auto d=c.newGate("DRIVER");
    c.setGateParameter(d,"OUTPUT_BITS","1"); c.setGateParameter(d,"OUTPUT_NUM","1");
    c.connectGateOutput(d,"OUT_0",a);
    settleCacheTest(c);
    auto time=c.getSystemTime();
    try {
        Circuit::TopologyEdit outer(c);
        c.connectJunction(j,a);
        { Circuit::TopologyEdit inner(c); c.connectJunction(j,b); }
        CHECK(c.getJunctionGroupIDs(b).size()==2);
        throw std::runtime_error("interrupted edit");
    } catch (const std::runtime_error &) {}
    c.refreshWireStates();
    CHECK(c.getWireState(b)==ONE);
    CHECK(c.getSystemTime()==time);
    {
        Circuit::TopologyEdit edit(c);
        c.disconnectGateOutput(d,"OUT_0");
        c.disconnectJunction(j,b);
    }
    c.refreshWireStates();
    CHECK(c.getWireState(a)==HI_Z); CHECK(c.getWireState(b)==HI_Z);
    CHECK(c.getSystemTime()==time);
}

TEST_CASE("batched LED connections leave unrelated paused driver events queued") {
    Circuit c;
    auto unrelated=c.newWire();
    auto driver=c.newGate("DRIVER");
    c.setGateParameter(driver,"OUTPUT_BITS","1");
    c.setGateParameter(driver,"OUTPUT_NUM","1");
    c.connectGateOutput(driver,"OUT_0",unrelated);
    c.stepOnlyGates();
    REQUIRE(c.getWireState(unrelated)==HI_Z);
    {
        Circuit::TopologyEdit edit(c);
        auto led=c.newGate("NODE");
        c.connectGateInput(led,"N_in0",c.newWire());
    }
    c.refreshWireStates();
    c.stepOnlyGates();
    CHECK(c.getSystemTime()==0);
    CHECK(c.getWireState(unrelated)==HI_Z);
    settleCacheTest(c);
    CHECK(c.getWireState(unrelated)==ONE);
}

TEST_CASE("new RAM does not send an unsolicited GUI memory reset") {
    Circuit c;
    auto ram=c.newGate("RAM");
    c.setGateParameter(ram,"ADDRESS_BITS","1");
    c.setGateParameter(ram,"DATA_BITS","1");
    c.setGateParameter(ram,"Address:0","1");
    settleCacheTest(c);
    for (const auto &update : c.getParamUpdateList())
        CHECK(update.paramName != "MemoryReset");
    CHECK(c.getGateParameter(ram,"Address:0")=="1");
}

TEST_CASE("cached junction split and merge preserves resolution and changed wires") {
    Circuit c;
    auto a=c.newWire(), b=c.newWire(), junction=c.newJunction();
    auto d0=c.newGate("DRIVER"), d1=c.newGate("DRIVER");
    for (auto d : {d0,d1}) c.setGateParameter(d,"OUTPUT_BITS","1");
    c.setGateParameter(d0,"OUTPUT_NUM","0"); c.setGateParameter(d1,"OUTPUT_NUM","1");
    c.connectGateOutput(d0,"OUT_0",a); c.connectGateOutput(d1,"OUT_0",b);
    c.connectJunction(junction,a); c.connectJunction(junction,b);
    settleCacheTest(c);
    CHECK(c.getWireState(a)==CONFLICT); CHECK(c.getWireState(b)==CONFLICT);
    c.setJunctionState(junction,false);
    ID_SET<IDType> changed; c.step(&changed);
    CHECK(changed.count(a)==1); CHECK(changed.count(b)==1);
    CHECK(c.getWireState(a)==ZERO); CHECK(c.getWireState(b)==ONE);
    c.setJunctionState(junction,true); c.refreshWireStates();
    CHECK(c.getWireState(a)==CONFLICT); CHECK(c.getWireState(b)==CONFLICT);
    c.deleteGate(d1); settleCacheTest(c);
    CHECK(c.getWireState(a)==ZERO); CHECK(c.getWireState(b)==ZERO);
    c.deleteWire(a); c.newWire(a); c.refreshWireStates();
    CHECK(c.getJunctionGroupIDs(a)==std::set<IDType>{a});
    CHECK(c.getWireState(b)==HI_Z);
}

TEST_CASE("queued junction changes invalidate warmed connectivity") {
    Circuit c;
    auto a=c.newWire(), b=c.newWire(), j=c.newJunction();
    c.connectJunction(j,a); c.connectJunction(j,b);
    REQUIRE(c.getJunctionGroupIDs(a).size()==2);
    c.createJunctionEvent(c.getSystemTime(),j,false);
    settleCacheTest(c,1);
    CHECK(c.getJunctionGroupIDs(a).size()==1);
    c.createJunctionEvent(c.getSystemTime(),j,true);
    settleCacheTest(c,1);
    CHECK(c.getJunctionGroupIDs(a).size()==2);
}
