#pragma once
#include <QCache>
#include <QImage>
#include <QFileInfo>
#include <QDateTime>
#include <QCryptographicHash>
#include <limits>

// Cache exact ART renders, not local tone/color/creative edits. A file change,
// exposure/saturation change, or requested detail/precision change gets a new key.
inline QString sourceStamp(const QString& path){
 QFileInfo f(path);
 if(!f.isFile())return {};
 return QString::fromLatin1(QCryptographicHash::hash((f.absoluteFilePath()+"|"+QString::number(f.size())+"|"+QString::number(f.lastModified().toMSecsSinceEpoch())).toUtf8(),QCryptographicHash::Sha256).toHex());
}
inline QString renderKey(const QString& stamp,int ev,int sat,bool detail,bool highPrecision){
 if(stamp.isEmpty())return {};
 return stamp+QString("|%1|%2|%3|%4").arg(ev).arg(sat).arg(detail).arg(highPrecision);
}
class RenderCache {
 QCache<QString,QImage> cache;
public:
 explicit RenderCache(qsizetype maxKiB=384*1024):cache(maxKiB){}
 QImage get(const QString& key){auto p=key.isEmpty()?nullptr:cache.object(key);return p?*p:QImage();}
 void put(const QString& key,const QImage& image){
  if(key.isEmpty()||image.isNull())return;
  const auto cost=(image.sizeInBytes()+1023)/1024;
  if(cost>cache.maxCost())return;
  cache.insert(key,new QImage(image),qMax<qsizetype>(1,cost));
 }
 qsizetype cost()const{return cache.totalCost();}
};
