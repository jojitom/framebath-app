#pragma once
#include "export_image.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
inline Tone decodeTone(const QString& data){
 Tone t;auto a=QJsonDocument::fromJson(data.toUtf8()).array();if(a.size()!=29&&a.size()!=30)return t;
 int* fields[]={&t.contrast,&t.brightness,&t.highlights,&t.shadows,&t.whites,&t.blacks,&t.black,&t.white,&t.mid};
 for(int i=0;i<9;++i){int lo=i<6?-100:i==6?0:i==7?1:25,hi=i<6?100:i==6?254:i==7?255:400;*fields[i]=qBound(lo,a[i].toInt(*fields[i]),hi);}
 if(t.black>=t.white)t.white=t.black+1;
 int i=9;for(auto& row:t.curves)for(auto& v:row)v=qBound(0,a[i++].toInt(v),255);
 if(a.size()==30){auto all=a[29].toArray();if(all.size()==4)for(int c=0;c<4;++c){auto row=all[c].toArray();if(row.size()>Tone::maxPoints)continue;Tone::Points points;for(auto v:row){auto xy=v.toArray();if(xy.size()!=2||!xy[0].isDouble()||!xy[1].isDouble()){points.clear();break;}points.push_back({xy[0].toInt(-1),xy[1].toInt(-1)});}if(Tone::valid(points))t.custom[c]=std::move(points);}}
 return t;
}
inline Color decodeColor(const QString& data){
 Color c;auto a=QJsonDocument::fromJson(data.toUtf8()).array();if(a.size()!=31&&a.size()!=37)return c;
 c.mono=a[0].isBool()?a[0].toBool():a[0].toInt()!=0;
 int i=1;for(auto* p:{&c.warmth,&c.tint,&c.vibrance})*p=qBound(-100,a[i++].toInt(*p),100);
 for(auto& v:c.mixer)v=qBound(-100,a[i++].toInt(v),100);
 for(auto& row:c.hsl)for(int j=0;j<3;++j)row[j]=qBound(j==0?-180:-100,a[i++].toInt(row[j]),j==0?180:100);
 for(auto& row:c.grade)for(int j=0;j<2;++j)row[j]=qBound(0,a[i++].toInt(row[j]),j==0?360:100);
 if(a.size()==37)for(auto& v:c.bwRanges)v=qBound(-100,a[i++].toInt(v),100);
 return c;
}
inline QString encodeTone(const Tone& t){
 QJsonArray a;for(auto v:{t.contrast,t.brightness,t.highlights,t.shadows,t.whites,t.blacks,t.black,t.white,t.mid})a.append(v);
 for(const auto& row:t.curves)for(auto v:row)a.append(v);
 QJsonArray all;bool custom=false;for(const auto& row:t.custom){QJsonArray points;for(auto p:row)points.append(QJsonArray{p[0],p[1]});all.append(points);custom|=!row.empty();}
 if(custom)a.append(all);return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}
inline QString encodeColor(const Color& c){
 QJsonArray a;for(auto v:{c.mono,c.warmth,c.tint,c.vibrance})a.append(v);
 for(auto v:c.mixer)a.append(v);for(const auto& row:c.hsl)for(auto v:row)a.append(v);for(const auto& row:c.grade)for(auto v:row)a.append(v);
 if(c.bwRanges!=decltype(c.bwRanges){})for(auto v:c.bwRanges)a.append(v);
 return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}
inline ExportEdits decodeExportEdits(const QJsonObject& snapshot,bool highPrecision){
 ExportEdits e;e.tone=decodeTone(snapshot.value("tone").toString());e.color=decodeColor(snapshot.value("color").toString());
 auto o=QJsonDocument::fromJson(snapshot.value("creative").toString().toUtf8()).object();
 e.grain.amount=qBound(0,o.value("amount").toInt(),100);e.grain.size=qBound(0,o.value("size").toInt(25),100);e.grain.rough=qBound(0,o.value("roughness").toInt(50),100);e.grain.colored=o.value("colored").toBool();e.lutStrength=qBound(0,o.value("strength").toInt(100),100);
 auto lut=o.value("lut").toString();if(!lut.isEmpty()){std::istringstream in(lut.toStdString());e.cube=Cube::read(in);}
 e.highPrecision=highPrecision;e.geometry=Geometry::fromData(snapshot.value("geometry").toString());return e;
}
