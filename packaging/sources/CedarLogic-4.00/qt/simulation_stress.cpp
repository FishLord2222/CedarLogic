#include "Simulation.h"
#include "SharedModel.h"
#include <QGuiApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>
#include <stdexcept>

static void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}
static cl::CircuitFile leds(int count, const std::string &mode) {
    cl::CircuitFile file;
    file.pages.push_back({});
    auto &page=file.pages.back();
    page.gates.push_back({"driver","AA_TOGGLE",{0,0},0,{}});
    for (int i=0; i<count; ++i)
        page.gates.push_back({"led"+std::to_string(i),"GA_LED",{double(i*3),0},0,{}});
    if (mode=="disconnected") return file;
    int wires=mode=="chain" ? count+1 : 1;
    for (int i=0; i<wires; ++i) {
        cl::WireInstance wire;
        wire.ids.push_back("wire"+std::to_string(i));
        cl::WireSegment segment;
        segment.id="segment"+std::to_string(i);
        if (!i) segment.connects.push_back({"driver","OUT_0"});
        if (mode=="chain") {
            if (i<count) segment.connects.push_back({"led"+std::to_string(i),"N_in0"});
            if (i) segment.connects.push_back({"led"+std::to_string(i-1),"N_in1"});
        } else {
            for (int k=0; k<count; ++k)
                segment.connects.push_back({"led"+std::to_string(k),"N_in0"});
        }
        wire.segments.push_back(std::move(segment));
        page.wires.push_back(std::move(wire));
    }
    return file;
}
static void exercise(int count, const std::string &mode) {
    auto file=leds(count,mode);
    DocumentIds ids(file);
    Simulation worker;
    SimulationFrame latest;
    bool received=false;
    QEventLoop loop;
    worker.onFrame=[&](const SimulationFrame &frame) { latest=frame; received=true; };
    auto wait=[&](const std::function<bool()> &done) {
        QTimer poll, timeout;
        poll.setInterval(1); timeout.setSingleShot(true);
        QObject::connect(&poll,&QTimer::timeout,[&] { if (received && (!latest.error.empty() || done())) loop.quit(); });
        QObject::connect(&timeout,&QTimer::timeout,&loop,&QEventLoop::quit);
        poll.start(); timeout.start(30000); loop.exec();
        require(received && latest.error.empty() && done(),"simulation stalled or failed");
    };
    worker.submit(file,1,true); worker.step(4);
    wait([&] { return latest.generation==1 && latest.time>=4; });
    for (int toggle=1; toggle<=6; ++toggle) {
        auto target=latest.time+3;
        auto state=toggle%2 ? ONE : ZERO;
        worker.setGateParameter(ids.gates.at("driver"),"OUTPUT_NUM",std::to_string(state));
        worker.step(3);
        wait([&] { return latest.time>=target; });
        for (const auto &wire : latest.wires) require(wire.second==state,"LED wire failed to follow driver");
    }
    auto prior=latest.time;
    file.pages[0].gates.push_back({"extra","GA_LED",{0,10},0,{}});
    worker.submit(file,2);
    wait([&] { return latest.generation==2; });
    require(latest.time==prior,"paused edit advanced simulation time");
    worker.setInterval(1); worker.setRunning(true);
    wait([&] { return latest.time>=prior+10; });
    worker.setRunning(false);
    worker.submit(leds(1,"disconnected"),3,true);
    wait([&] { return latest.generation==3; });
    std::cout << mode << ',' << count << ": toggles, paused edit, run, stop, replacement passed\n";
}
int main(int argc,char **argv) {
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
    QGuiApplication app(argc,argv);
    try {
        gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
        exercise(3500,"disconnected");
        exercise(3500,"chain");
        exercise(5000,"chain");
        exercise(5000,"shared");
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
