#include "Appearance.h"
#include "BundledThemes.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QRegularExpression>
#include <QUuid>
#include <cmath>
#include <cstring>

namespace {
struct Role { const char *key, *label, *group, *light, *dark; bool alpha=false; };
const Role roles[] = {
 {"ui.background","Window background","Interface","#f5f6f8","#191c20"},
 {"ui.panel","Panels and menus","Interface","#ffffff","#23272d"},
 {"ui.raised","Buttons and hover","Interface","#e9edf2","#2c3239"},
 {"ui.border","Borders","Interface","#cbd2da","#3b424b"},
 {"ui.text","Main text","Interface","#202936","#ecf1f7"},
 {"ui.muted","Secondary / disabled text","Interface","#536174","#a3adbb"},
 {"ui.accent","Accent and focus","Interface","#007e83","#00c5c8"},
 {"ui.accentText","Text on accent","Interface","#ffffff","#101418"},
 {"canvas.background","Canvas background","Canvas","#ffffff","#1e1e1e"},
 {"canvas.gate","Gate outlines","Canvas","#0d0d0d","#ffffff"},
 {"canvas.label","Text and TO/FROM labels","Canvas","#0d0d0d","#ffffff"},
 {"canvas.grid","Grid","Canvas","#14000014","#1fffffff",true},
 {"canvas.selection","Selection outline","Canvas","#0066ff","#0066ff"},
 {"canvas.selectionFill","Selection fill","Canvas","#4d0066ff","#4d0066ff",true},
 {"canvas.preview","Wire preview","Canvas","#00c700","#00c700"},
 {"canvas.pin","Pin / wire hover","Canvas","#ff0000","#ff0000"},
 {"canvas.target","Connection targets","Canvas","#4d4dff","#4d4dff"},
 {"signal.low","Low / 0","Signals","#000000","#ffffff"},
 {"signal.high","High / 1","Signals","#ff0000","#e60000"},
 {"signal.floating","Floating / disconnected","Signals","#00c700","#00c700"},
 {"signal.unknown","Unknown","Signals","#4d4dff","#4d4dff"},
 {"signal.conflict","Conflicting drivers","Signals","#00ffff","#00ffff"},
 {"signal.displayOn","Lit display segments","Signals","#ff0000","#ff0000"},
 {"signal.displayUnknown","Unknown display segments","Signals","#4d4dff","#4d4dff"},
 {"scope.background","Scope background","Oscilloscope","#f5f6f8","#191c20"},
 {"scope.grid","Scope grid","Oscilloscope","#cbd2da","#3b424b"},
 {"scope.text","Scope labels","Oscilloscope","#536174","#a3adbb"},
 {"scope.low","Low trace","Oscilloscope","#202936","#ecf1f7"},
 {"scope.high","High trace","Oscilloscope","#ff0000","#ff0000"},
 {"scope.floating","Floating trace","Oscilloscope","#00c700","#00c700"},
 {"scope.unknown","Unknown trace","Oscilloscope","#4d4dff","#4d4dff"},
 {"scope.conflict","Conflicting trace","Oscilloscope","#00ffff","#00ffff"}
};
QString colorString(const QColor &c) { return c.name(c.alpha()==255 ? QColor::HexRgb : QColor::HexArgb); }
}
QVariantList Appearance::colorRoles() const {
 QVariantList out;
 for(const auto &r:roles)out<<QVariantMap{{"key",r.key},{"label",r.label},{"group",r.group},{"alpha",r.alpha}};
 return out;
}
QVariantMap Appearance::defaultTheme() const {
 QVariantMap light,darkPalette;
 for(const auto &r:roles){light[r.key]=r.light;darkPalette[r.key]=r.dark;}
 const QMap<QString,QPair<QString,QString>> accents{{"Teal",{"#007e83","#00c5c8"}},{"Blue",{"#246bd5","#62a4ff"}},{"Purple",{"#7843c5","#b69aff"}},{"Orange",{"#a95500","#ffb15c"}},{"Green",{"#177a43","#68d996"}},{"Rose",{"#b32e65","#ff8caf"}}};
 auto pair=accents.value(accentName(),accents["Teal"]);light["ui.accent"]=pair.first;darkPalette["ui.accent"]=pair.second;
 return {{"format","cedarlogic-theme"},{"version",1},{"id","default"},{"name","CedarLogic"},{"shape",settings.value("appearance/builtinShape","rounded").toString()=="square"?"square":"rounded"},{"palettes",QVariantMap{{"light",light},{"dark",darkPalette}}}};
}
QVariantList Appearance::savedThemes() const {
 auto data=settings.value("appearance/themes").toByteArray();
 if(data.size()>1024*1024)return {};
 return QJsonDocument::fromJson(data).array().toVariantList();
}
void Appearance::seedBundledThemes() {
 // Install each starter once per profile. Never overwrite an imported or
 // edited palette, change the active theme, or resurrect a deleted preset.
 auto library=savedThemes();bool changed=false;
 const std::pair<const char*,const char*> bundled[]={
   {"preset-gruvbox",CedarBundledThemes::Gruvbox}};
 for(const auto& preset:bundled) {
  const QString marker="appearance/presetSeeded/"+QString::fromLatin1(preset.first);
  if(settings.value(marker,false).toBool())continue;
  auto doc=QJsonDocument::fromJson(QByteArray::fromRawData(preset.second,int(std::strlen(preset.second)))).toVariant().toMap();
  bool exists=false;for(const auto& entry:library)if(entry.toMap()["name"].toString().compare(doc["name"].toString(),Qt::CaseInsensitive)==0){exists=true;break;}
  if(!exists){if(library.size()>=100)continue;doc["id"]=QString::fromLatin1(preset.first);library<<doc;changed=true;}
  settings.setValue(marker,true);
 }
 if(changed)settings.setValue("appearance/themes",QJsonDocument(QJsonArray::fromVariantList(library)).toJson(QJsonDocument::Compact));
 settings.sync();
}
QVariantList Appearance::themeLibrary() const {
 QVariantList out{QVariantMap{{"id","default"},{"name","CedarLogic (built-in)"}}};
 for(const auto &v:previewing?previewLibrary:savedThemes()) {
  auto d=v.toMap();out<<QVariantMap{{"id",d["id"]},{"name",d["name"]}};
 }
 return out;
}
QVariantMap Appearance::findTheme(const QString &id) const {
 for(const auto &v:previewing?previewLibrary:savedThemes())if(v.toMap()["id"]==id)return v.toMap();
 return defaultTheme();
}
QVariantMap Appearance::themeDocument() const {
 if(liveThemePreview)return previewDocument;
 if(cachedDocument.isEmpty()) {
  const auto active=settings.value("appearance/theme","default").toString();
  cachedDocument=defaultTheme();
  for(const auto &entry:savedThemes())if(entry.toMap()["id"]==active){cachedDocument=entry.toMap();break;}
 }
 return cachedDocument;
}
bool Appearance::rounded() const { return themeDocument()["shape"]!="square"; }
QColor Appearance::color(const QString &role) const {
 if(cachedColors.isEmpty() || cachedDark!=dark()) {
  cachedDark=dark();const auto document=themeDocument();
  auto palette=document["palettes"].toMap().value(cachedDark?"dark":"light").toMap();
  for(const auto &r:roles){QColor c(palette.value(r.key).toString());cachedColors[r.key]=c.isValid()?c:QColor(cachedDark?r.dark:r.light);}
  if(document["id"]=="default")cachedColors["ui.accent"]=colorForName(accentName());
 }
 return cachedColors.value(role,cachedColors.value("ui.text"));
}

bool Appearance::failTheme(const QString &message) {
 lastThemeError=message;emit themeErrorChanged();return false;
}
bool Appearance::validColor(const QString &value,bool alpha) const {
 static const QRegularExpression hex("^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$");
 QColor c(value);return hex.match(value).hasMatch() && c.isValid() && (alpha || c.alpha()==255);
}
bool Appearance::validateTheme(const QVariantMap &input,QVariantMap &output) {
 if(input.value("format").metaType().id()!=QMetaType::QString || input.value("format").toString()!="cedarlogic-theme" || !QStringList{"int","qlonglong","double"}.contains(QString::fromLatin1(input.value("version").metaType().name())) || input.value("version").toDouble()!=1.0)
  return failTheme("This is not a supported CedarLogic theme (format version 1).");
 const auto name=input.value("name").toString().trimmed();
 if(input.value("name").metaType().id()!=QMetaType::QString || name.isEmpty() || name.size()>80 || name.contains(QRegularExpression("[\\x00-\\x1f]")))return failTheme("Use a theme name between 1 and 80 characters.");
 const auto shape=input.value("shape").toString();
 if(shape!="rounded" && shape!="square")return failTheme("Theme shape must be rounded or square.");
 QVariantMap palettes;
 const auto source=input.value("palettes").toMap();
 for(const auto &mode:{QString("light"),QString("dark")}) {
  const auto palette=source.value(mode).toMap();QVariantMap normalized;
  if(palette.size()!=int(sizeof(roles)/sizeof(*roles)))return failTheme("Each palette must contain all supported color roles.");
  for(const auto &r:roles) {
   const auto value=palette.value(r.key).toString();
   if(!validColor(value,r.alpha))return failTheme(QString("Invalid color for %1 (%2). Use #RRGGBB%3.").arg(r.label,mode,r.alpha?" or #AARRGGBB":""));
   normalized[r.key]=colorString(QColor(value));
  }
  palettes[mode]=normalized;
 }
 output={{"format","cedarlogic-theme"},{"version",1},{"name",name},{"shape",shape},{"palettes",palettes},{"id",input.value("id",QString())}};
 if(output["id"]=="default") {
  const auto builtin=defaultTheme();
  if(output["name"]!=builtin["name"] || output["shape"]!=builtin["shape"] || output["palettes"]!=builtin["palettes"])output["id"]=QString();
 }
 lastThemeError.clear();emit themeErrorChanged();return true;
}
void Appearance::beginThemePreview() {
 if(previewing)return;
 previewDocument=themeDocument();previewLibrary=savedThemes();previewMode=mode();previewing=true;
 lastThemeError.clear();emit themeLibraryChanged();
}
bool Appearance::previewTheme(const QVariantMap &document,const QString &mode) {
 QVariantMap checked;
 if(!QStringList{"system","light","dark"}.contains(mode))return failTheme("Choose System, Light or Dark appearance.");
 if(!validateTheme(document,checked))return false;
 beginThemePreview();previewDocument=checked;previewMode=mode;liveThemePreview=true;cachedColors.clear();cachedDocument.clear();synchronize();emit changed();return true;
}
void Appearance::cancelThemePreview() {
 if(!previewing)return;
 const bool wasLive=liveThemePreview;previewing=false;liveThemePreview=false;previewDocument.clear();previewLibrary.clear();previewMode.clear();
 if(wasLive){cachedColors.clear();cachedDocument.clear();synchronize();emit changed();}emit themeLibraryChanged();
}
void Appearance::storeThemes(const QVariantList &library) {
 if(previewing)previewLibrary=library;
 else {settings.setValue("appearance/themes",QJsonDocument(QJsonArray::fromVariantList(library)).toJson(QJsonDocument::Compact));settings.sync();emit changed();}
 emit themeLibraryChanged();
}
QString Appearance::saveTheme(const QVariantMap &document,const QString &name,bool duplicate) {
 auto candidate=document;candidate["name"]=name;QVariantMap checked;
 if(!validateTheme(candidate,checked))return {};
 auto list=previewing?previewLibrary:savedThemes();auto id=checked["id"].toString();
 if(duplicate || id.isEmpty() || id=="default")id=QUuid::createUuid().toString(QUuid::WithoutBraces);
 for(const auto &v:list)if(v.toMap()["name"].toString().compare(checked["name"].toString(),Qt::CaseInsensitive)==0 && v.toMap()["id"]!=id){failTheme("A theme with that name already exists. Choose a different name.");return {};}
 checked["id"]=id;bool replaced=false;
 for(auto &v:list)if(v.toMap()["id"]==id){v=checked;replaced=true;break;}
 if(!replaced){if(list.size()>=100){failTheme("The theme library is full (100 themes).");return {};}list<<checked;}
 storeThemes(list);return id;
}
bool Appearance::deleteTheme(const QString &id) {
 if(id.isEmpty() || id=="default")return failTheme("The built-in theme cannot be deleted.");
 auto list=previewing?previewLibrary:savedThemes();bool found=false;
 for(auto it=list.begin();it!=list.end();++it)if(it->toMap()["id"]==id){list.erase(it);found=true;break;}
 if(!found)return failTheme("Theme not found.");
 storeThemes(list);
 if(previewing)return true;
 if(settings.value("appearance/theme")==id)settings.setValue("appearance/theme","default");
 cachedColors.clear();cachedDocument.clear();synchronize();emit changed();return true;
}
bool Appearance::applyBasicAppearance(const QVariantMap &document,const QString &mode) {
 QVariantMap checked;
 if(!QStringList{"system","light","dark"}.contains(mode))return failTheme("Choose System, Light or Dark appearance.");
 if(!validateTheme(document,checked))return false;
 const auto active=themeDocument();
 // A basic shape edit of the built-in palette is a preference, not a named
 // theme. Preserve explicit preset/color/name edits if Advanced was hidden
 // after editing them, and keep real duplicate-name validation for those.
 const auto id=checked["id"].toString();
 if(active["id"]=="default" && (id.isEmpty() || id=="default") &&
    checked["palettes"]==active["palettes"] &&
    (checked["name"]==active["name"] || checked["name"]=="My theme")) {
  settings.setValue("appearance/builtinShape",checked["shape"]);
  cachedDocument.clear();
  return applyTheme(defaultTheme(),mode);
 }
 return applyTheme(checked,mode);
}
bool Appearance::applyTheme(const QVariantMap &document,const QString &mode) {
 QVariantMap checked;
 if(!QStringList{"system","light","dark"}.contains(mode))return failTheme("Choose System, Light or Dark appearance.");
 if(!validateTheme(document,checked))return false;
 beginThemePreview();
 auto id=checked["id"].toString();
 if(id!="default") {
  id=saveTheme(checked,checked["name"].toString());if(id.isEmpty())return false;
 }
 settings.setValue("appearance/themes",QJsonDocument(QJsonArray::fromVariantList(previewLibrary)).toJson(QJsonDocument::Compact));
 settings.setValue("appearance/theme",id);settings.setValue("appearance/mode",mode);settings.sync();
 previewing=false;liveThemePreview=false;previewDocument.clear();previewLibrary.clear();previewMode.clear();
 cachedColors.clear();cachedDocument.clear();synchronize();emit changed();emit themeLibraryChanged();return true;
}

QString Appearance::importThemeFile(const QString &path) {
 if(path.isEmpty())return {};
 QFile input(path);
 if(!input.open(QIODevice::ReadOnly)){failTheme("Could not open theme: "+input.errorString());return {};}
 if(input.size()>256*1024){failTheme("Theme files must be smaller than 256 KiB.");return {};}
 QJsonParseError error;auto json=QJsonDocument::fromJson(input.readAll(),&error);
 if(error.error!=QJsonParseError::NoError || !json.isObject()){failTheme("Invalid theme JSON: "+error.errorString());return {};}
 auto document=json.toVariant().toMap();document["id"]=QString();QVariantMap checked;
 if(!validateTheme(document,checked))return {};
 auto original=checked["name"].toString();auto name=original;int suffix=2;
 auto exists=[&](const QString &n){for(const auto &v:themeLibrary())if(v.toMap()["name"].toString().compare(n,Qt::CaseInsensitive)==0)return true;return false;};
 while(exists(name))name=original.left(70)+QString(" (%1)").arg(suffix++);
 return saveTheme(checked,name,true);
}
bool Appearance::exportThemeFile(const QVariantMap &document,const QString &path) {
 if(path.isEmpty())return false;
 QVariantMap checked;if(!validateTheme(document,checked))return false;
 checked.remove("id");auto bytes=QJsonDocument::fromVariant(checked).toJson(QJsonDocument::Indented);
 QSaveFile file(path);
 if(!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit())return failTheme("Could not export theme: "+file.errorString());
 lastThemeError.clear();emit themeLibraryChanged();return true;
}
double Appearance::contrast(const QColor &fg,const QColor &bg) const {
 auto luminance=[](const QColor &c){auto linear=[](double n){return n<=.04045?n/12.92:std::pow((n+.055)/1.055,2.4);};return .2126*linear(c.redF())+.7152*linear(c.greenF())+.0722*linear(c.blueF());};
 auto a=luminance(fg),b=luminance(bg);return (std::max(a,b)+.05)/(std::min(a,b)+.05);
}
cl::render::RenderStyle Appearance::renderStyle() const {
 auto style=cl::render::RenderStyle::screen(dark());
 if(themeDocument().value("id")=="default")return style;
 auto palette=themeDocument()["palettes"].toMap().value(dark()?"dark":"light").toMap();
 for(auto i=palette.begin();i!=palette.end();++i){QColor c(i.value().toString());if(c.isValid())style.colors[i.key().toStdString()]={float(c.redF()),float(c.greenF()),float(c.blueF()),float(c.alphaF())};}
 return style;
}

QVariantMap Appearance::colorPalette() const {
 color("ui.text");QVariantMap result;
 for(auto i=cachedColors.begin();i!=cachedColors.end();++i)result[i.key()]=i.value();
 return result;
}
