#include "Appearance.h"
#include "Canvas.h"
#include "Editor.h"
#include <QApplication>
#include <QTemporaryDir>
#include <chrono>
#include <iostream>
int main(int argc,char **argv) {
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME",config.path().toUtf8());
    QApplication app(argc,argv);
    gateLibrary().libParser=LibraryParse(std::string(CEDAR_SOURCE_RES)+"/cl_gatedefs.xml");
    Appearance theme;
    Editor editor(&theme);
    editor.edit("Benchmark grid",[](cl::CircuitFile &file) {
        file.pages.resize(1); auto &page=file.pages[0]; page.gates.clear(); page.wires.clear();
        for (int i=0;i<5000;++i)
            page.gates.push_back({"bench-led-"+std::to_string(i),"GA_LED",{double((i%100)*5),double((i/100)*5)},0,{}});
    });
    Canvas canvas; canvas.setWidth(800);canvas.setHeight(480);
    canvas.setAppearance(&theme);canvas.setEditor(&editor);
    canvas.renderImage(800,480,false); // Warm fonts and geometry.
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<30;++i) {
        if(canvas.renderImage(800,480,false).isNull())return 1;
    }
    std::cout<<"5000-LED grid, 30 viewport renders, ms="
             <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
