// Headless, deterministic LED workloads. Usage: benchmark_logic MODE COUNT STEPS
// MODE: disconnected, shared, chain, independent, nets, drivers. No GUI is measured.
#include "logic_circuit.h"
#include <chrono>
#include <iostream>
#include <stdexcept>

using Clock = std::chrono::steady_clock;
class BenchmarkCircuit : public Circuit {
public:
    void addInactiveDrivers(IDType id, int count) {
        auto wire=getWire(id);
        for (int i=0; i<count; ++i) {
            wire->connectInput(1000000+i,"OUT");
            wire->setInputState(1000000+i,"OUT",HI_Z);
        }
    }
};
static double ms(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now()-start).count();
}
int main(int argc, char **argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "chain";
        const int count = argc > 2 ? std::stoi(argv[2]) : 500;
        const int steps = argc > 3 ? std::stoi(argv[3]) : 20;
        if (count < 1 || steps < 1 || (mode != "chain" && mode != "shared" &&
                mode != "disconnected" && mode != "independent" && mode != "nets" && mode != "drivers"))
            throw std::runtime_error("invalid workload");
        auto start = Clock::now();
        BenchmarkCircuit c;
        if (argc > 4) c.setMaxSimulationThreads(std::stoul(argv[4]));
        std::vector<IDType> drivers, wires;
        auto driver = [&] {
            auto id = c.newGate("DRIVER");
            c.setGateParameter(id, "OUTPUT_BITS", "1");
            c.setGateParameter(id, "OUTPUT_NUM", "0");
            drivers.push_back(id);
            return id;
        };
        {
        Circuit::TopologyEdit edit(c);
        if (mode == "nets" || mode == "drivers") {
            for (int group=0; group<64; ++group) {
                auto junction=c.newJunction();
                auto d=driver();
                for (int i=0; i<(mode=="drivers" ? 1 : count); ++i) {
                    wires.push_back(c.newWire());
                    c.connectJunction(junction,wires.back());
                    if (!i) c.connectGateOutput(d,"OUT_0",wires.back());
                    if (mode=="drivers") c.addInactiveDrivers(wires.back(),count);
                }
            }
        } else {
        if (mode != "disconnected") {
            wires.push_back(c.newWire());
            c.connectGateOutput(driver(), "OUT_0", wires.back());
        }
        for (int i=0; i<count; ++i) {
            auto led = c.newGate("NODE");
            if (mode == "disconnected") continue;
            if (mode == "independent" && i) {
                wires.push_back(c.newWire());
                c.connectGateOutput(driver(), "OUT_0", wires.back());
            }
            c.connectGateInput(led, "N_in0", wires.back());
            if (mode == "chain") {
                wires.push_back(c.newWire());
                c.connectGateInput(led, "N_in1", wires.back());
            }
        }
        }
        }
        double setup = ms(start);
        auto step = [&] { ID_SET<IDType> changed; c.step(&changed); c.clearParamUpdateList(); };
        start = Clock::now();
        for (int i=0; i<4; ++i) step();
        double settle = ms(start);
        start = Clock::now();
        for (int i=0; i<steps; ++i) {
            for (auto id : drivers) c.setGateParameter(id, "OUTPUT_NUM", std::to_string((i+1)%2));
            for (int s=0; s<3; ++s) step();
            for (auto wire : wires)
                if (c.getWireState(wire) != ((i+1)%2 ? ONE : ZERO))
                    throw std::runtime_error("incorrect wire state");
        }
        double active = ms(start);
        start = Clock::now();
        for (int i=0; i<steps*3; ++i) step();
        double idle = ms(start);
        std::cout << "mode,count,transitions,setup_ms,settle_ms,active_ms,idle_ms\n"
                  << mode << ',' << count << ',' << steps << ',' << setup << ','
                  << settle << ',' << active << ',' << idle << '\n';
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n'; return 1;
    }
}
