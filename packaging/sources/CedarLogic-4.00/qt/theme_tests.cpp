#include "Appearance.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QProcess>
#include <QSettings>
#include <iostream>
#include <stdexcept>
void check(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
void color(QVariantMap &doc,const QString &mode,const QString &role,const QString &value){auto palettes=doc["palettes"].toMap();auto p=palettes[mode].toMap();p[role]=value;palettes[mode]=p;doc["palettes"]=palettes;}
int main(int argc,char **argv){
 QGuiApplication app(argc,argv);QSettings::setDefaultFormat(QSettings::IniFormat);
 if(argc==3 && QString(argv[1])=="--probe"){
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,QString::fromUtf8(argv[2]));Appearance theme;
  return theme.color("ui.background")==QColor("#112233") && !theme.rounded() && theme.mode()=="dark"?0:1;
 }
 QTemporaryDir temp;QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,temp.path());
 {QSettings settings(QSettings::IniFormat,QSettings::UserScope,"CedarLogic","CedarLogic-Qt");settings.setValue("migration/legacyImported",true);settings.sync();}
 try {
  Appearance theme;const auto original=theme.themeDocument();const auto initialColor=theme.background();
  check(theme.themeLibrary().size()==2 && theme.colorRoles().size()==32 && theme.rounded(),"Wrong built-in theme schema");
  auto gruvbox=theme.findTheme("preset-gruvbox");
  check(gruvbox["name"]=="Gruvbox","Included Gruvbox preset missing");
  {Appearance again;check(again.themeLibrary().size()==2,"Restart duplicated included presets");}
  check(theme.applyBasicAppearance(gruvbox,"dark"),"Basic preferences could not choose Gruvbox");
  auto square=theme.themeDocument();square["shape"]="square";check(theme.applyBasicAppearance(square,"dark")&&!theme.rounded()&&theme.themeLibrary().size()==2,"Basic preset shape edit caused a duplicate-name error");
  check(theme.applyTheme(original,"system"),"Could not restore default");
  auto document=theme.defaultTheme();document["name"]="Ocean";document["shape"]="square";
  for(auto mode:{"light","dark"}){color(document,mode,"ui.background","#112233");color(document,mode,"canvas.gate","#44aa55");color(document,mode,"signal.high","#ff8800");color(document,mode,"canvas.grid","#33445566");}
  check(theme.previewTheme(document,"dark"),"Valid theme cannot be previewed");
  check(theme.background()==QColor("#112233") && !theme.rounded() && theme.radius(8)==0,"Preview does not affect UI / shape");
  auto style=theme.renderStyle();check(style.colors.size()==32 && style.circuitColor().g>.6 && style.wire(cl::render::WireState::High,false).color.g>.5,"Custom circuit colors not propagated");
  {Appearance other;check(other.themeDocument()==original,"Preview leaked into saved settings");}
  theme.cancelThemePreview();check(theme.themeDocument()==original && theme.background()==initialColor,"Cancel did not restore appearance");
  theme.beginThemePreview();auto id=theme.saveTheme(document,"Ocean",true);
  check(theme.themeDocument()==original && theme.background()==initialColor,"Pending library session changed applied appearance");check(!id.isEmpty(),"Cannot save named theme");
  check(theme.saveTheme(document,"Ocean",true).isEmpty(),"Duplicate name overwrote another theme");
  const auto path=temp.filePath(QString::fromUtf8("my thème.cedartheme.json"));
  check(theme.exportThemeFile(theme.findTheme(id),path),"Cannot export theme");
  QFile file(path);check(file.open(QIODevice::ReadOnly),"Export missing");auto json=QJsonDocument::fromJson(file.readAll()).toVariant().toMap();file.close();check(!json.contains("id") && json["format"]=="cedarlogic-theme","Export leaked local ID or omitted format");
  auto imported=theme.importThemeFile(path);check(!imported.isEmpty() && imported!=id && theme.findTheme(imported)["name"]=="Ocean (2)","Import did not preserve existing named theme");
  check(theme.findTheme(imported)["palettes"]==theme.findTheme(id)["palettes"],"Export/import lost colors or alpha");
  const auto before=theme.themeLibrary();
  auto reject=[&](QVariantMap doc){QFile bad(temp.filePath("bad.json"));check(bad.open(QIODevice::WriteOnly),"Cannot create invalid fixture");bad.write(QJsonDocument::fromVariant(doc).toJson());bad.close();check(theme.importThemeFile(bad.fileName()).isEmpty(),"Invalid theme accepted");check(theme.themeLibrary()==before,"Invalid import changed library");};
  auto bad=document;bad["version"]=2;reject(bad);bad=document;bad["version"]="1";reject(bad);
  bad=document;color(bad,"dark","ui.text","#11223344");reject(bad);bad=document;color(bad,"dark","ui.text","garbage");reject(bad);
  bad=document;bad.remove("palettes");reject(bad);bad=document;bad["name"]=42;reject(bad);bad=document;bad["format"]=true;reject(bad);
  {QFile huge(temp.filePath("large.json"));check(huge.open(QIODevice::WriteOnly),"Cannot create large fixture");huge.write(QByteArray(256*1024+1,' '));huge.close();check(theme.importThemeFile(huge.fileName()).isEmpty(),"Oversized theme accepted");}
  check(!theme.exportThemeFile(document,temp.path()),"Export to a directory succeeded");
  theme.cancelThemePreview();check(theme.themeLibrary().size()==2,"Cancelled library edits persisted");
  check(theme.applyTheme(document,"dark"),"Cannot apply custom theme");
  auto active=theme.themeDocument();check(!active["id"].toString().isEmpty() && active["id"]!="default","Custom theme did not receive an ID");
  QProcess probe;probe.start(QCoreApplication::applicationFilePath(),{"--probe",temp.path()});check(probe.waitForFinished(15000) && probe.exitCode()==0,"Applied theme did not persist across process restart");
  auto updated=active;color(updated,"dark","ui.background","#223344");
  check(!theme.saveTheme(updated,updated["name"].toString()).isEmpty() && theme.background()==QColor("#223344"),"Saving an active theme left the resolved palette stale");
  active=theme.themeDocument();
  theme.beginThemePreview();check(theme.deleteTheme(active["id"].toString()),"Cannot delete custom theme");theme.cancelThemePreview();check(theme.themeDocument()==active,"Cancelled delete did not restore active theme");
  theme.beginThemePreview();check(theme.deleteTheme(active["id"].toString()),"Cannot stage active theme deletion");
  check(theme.themeDocument()==active,"Staged deletion changed active appearance before Apply");
  theme.setSessionMode("light");check(theme.themeDocument()==active,"System appearance change activated a pending deletion");theme.setSessionMode("");
  auto invalid=theme.defaultTheme();invalid["name"]=QString();
  check(!theme.applyTheme(invalid,"light") && theme.themeDocument()==active,"Failed Apply changed the active theme");
  theme.cancelThemePreview();
  check(!theme.deleteTheme("default"),"Built-in theme can be deleted");
  auto mono=theme.renderStyle();mono.colorOutput=false;mono.showLiveState=false;
  check(mono.background().r==1 && mono.wire(cl::render::WireState::High,false).color.r==0 && mono.gateStroke(cl::render::GateKind::Generic).r==0,"Theme changed black-and-white print semantics");
  check(theme.contrast(Qt::black,Qt::white)>20.9 && theme.contrast(Qt::white,Qt::white)==1,"Contrast calculation is incorrect");
  check(theme.applyTheme(theme.defaultTheme(),"light"),"Cannot restore built-in for basic shape test");
  auto named=theme.defaultTheme();named["name"]="My theme";
  check(!theme.saveTheme(named,"My theme",true).isEmpty(),"Cannot create existing My theme fixture");
  const auto libraryBeforeBasic=theme.themeLibrary();
  for(auto shape:{"square","rounded","square"}) {
    auto basic=theme.defaultTheme();basic["id"]="";basic["name"]="My theme";basic["shape"]=shape;
    check(theme.applyBasicAppearance(basic,"light"),"Basic shape collided with a saved theme");
    check(theme.themeDocument()["id"]=="default" && theme.rounded()==(QString(shape)=="rounded"),"Basic shape did not update built-in appearance");
    check(theme.themeLibrary()==libraryBeforeBasic,"Basic shape modified the named theme library");
    Appearance reloaded;check(reloaded.rounded()==theme.rounded(),"Basic shape did not persist across reload");
  }
  auto invalidShape=theme.defaultTheme();invalidShape["shape"]="invalid";
  check(!theme.applyBasicAppearance(invalidShape,"light") && !theme.rounded(),"Invalid basic shape modified appearance");
  auto libraryBeforeReset=theme.themeLibrary();theme.resetDefaults();
  check(theme.themeLibrary()==libraryBeforeReset && theme.rounded() && theme.themeDocument()["id"]=="default","Resetting preferences erased named themes");
  std::cout<<"Theme preview/cancel/apply, named library, JSON roundtrip, collisions, invalid/future/oversized imports, restart, deletion rollback, shape, circuit colors and monochrome output passed\n";
 }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
