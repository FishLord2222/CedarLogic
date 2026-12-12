#include "Editor.h"
#include "Settings.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextDocument>
#include <algorithm>
#include <set>

QVariantList Editor::helpIndex() const {
 QFile file(QString::fromStdString(appConfig().resourcesDir)+"/help/KLS_Logic.hhk");
 if(!file.open(QIODevice::ReadOnly))return {};
 const auto options=QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption;
 const QRegularExpression objects("<object\\b[^>]*>.*?</object\\s*>",options),params("<param\\b[^>]*>",options),name("name\\s*=\\s*\"([^\"]*)\"",options),value("value\\s*=\\s*\"([^\"]*)\"",options);
 QVariantList result;std::set<std::pair<QString,QString>> seen;auto entries=objects.globalMatch(QString::fromLatin1(file.readAll()));
 while(entries.hasNext()) {
  auto fields=params.globalMatch(entries.next().captured());QString title,topic;
  while(fields.hasNext()){auto field=fields.next().captured();auto key=name.match(field).captured(1),text=value.match(field).captured(1);if(key.compare("Name",Qt::CaseInsensitive)==0)title=text;if(key.compare("Local",Qt::CaseInsensitive)==0)topic=text.section('#',0,0);}
  title.replace("&amp;","&");
  if(title.isEmpty()||topic.isEmpty()||QFileInfo(topic).fileName()!=topic||!topic.endsWith(".htm",Qt::CaseInsensitive)||!seen.insert({title,topic}).second)continue;
  if(!QFileInfo::exists(QString::fromStdString(appConfig().resourcesDir)+"/help/"+topic))continue;
  result<<QVariantMap{{"title",title},{"file",topic}};
 }
 std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.toMap()["title"].toString().compare(b.toMap()["title"].toString(),Qt::CaseInsensitive)<0;});return result;
}
QVariantList Editor::helpSearch(const QString& query) const {
 const auto text=query.left(200).simplified().toLower();if(text.isEmpty())return {};
 const auto root=QString::fromStdString(appConfig().resourcesDir);
 if(helpSearchRoot!=root){helpSearchRoot=root;helpSearchDocuments.clear();}
 if(helpSearchDocuments.isEmpty()) {
  QMap<QString,QVariantMap> pages;
  for(auto row:helpTopics()){auto entry=row.toMap();auto file=entry["file"].toString();if(!file.isEmpty())pages[file]={{"title",entry["title"]},{"file",file},{"keywords",QString()}};}
  for(auto row:helpIndex()){auto entry=row.toMap();auto file=entry["file"].toString();if(!pages.contains(file))pages[file]=entry;pages[file]["keywords"]=pages[file]["keywords"].toString()+" "+entry["title"].toString();}
  static const QRegularExpression spaces("\\s+");
  for(auto page:pages){auto file=page["file"].toString();if(!QFileInfo::exists(root+"/help/"+file))continue;QTextDocument document;document.setHtml(helpText(file));const auto body=document.toPlainText().replace(spaces," ").trimmed();page["body"]=body;page["lower"]=body.toLower();page["heading"]=(page["title"].toString()+" "+page["keywords"].toString()).toLower();helpSearchDocuments<<page;}
 }
 const auto terms=text.split(' ',Qt::SkipEmptyParts);QVariantList found;
 for(const auto& item:helpSearchDocuments){const auto doc=item.toMap();const auto heading=doc["heading"].toString(),body=doc["lower"].toString();bool matches=true;int score=0,position=-1;
  for(const auto& term:terms){const bool inTitle=heading.contains(term);const int at=body.indexOf(term);if(!inTitle&&at<0){matches=false;break;}score+=inTitle?10:1;if(at>=0&&(position<0||at<position))position=at;}
  if(!matches)continue;const auto original=doc["body"].toString();const int start=std::max(0,position-55);auto snippet=original.mid(start,190);if(start)snippet="…"+snippet;if(start+190<original.size())snippet+="…";
  found<<QVariantMap{{"title",doc["title"]},{"file",doc["file"]},{"snippet",snippet},{"score",score}};
 }
 std::stable_sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.toMap()["score"].toInt()>b.toMap()["score"].toInt();});if(found.size()>100)found=found.mid(0,100);return found;
}
