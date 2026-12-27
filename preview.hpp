#pragma once
#include <QImage>
#include <QColorSpace>
#include "extended.hpp"
#include "parallel_rows.hpp"
#include <stdexcept>
#include <limits>

// Preview-only approximation for ART controls while its exact RAW render is pending.
inline RGB draftArt(RGB p,double gain,double saturation){
 const double l=Color::luma(p);
 for(auto &v:p)v=(l+(v-l)*saturation)*gain;
 return p;
}
inline QImage editPreview(QImage source,const Tone& tone,const Color& color,const Cube& cube,const Grain& grain,int strength,bool draft,double exposureDelta,int oldSat,int newSat,unsigned threadLimit=0){
 if(source.isNull())return {};
 if(draft && qMax(source.width(),source.height())>900)
  source=source.scaled(900,900,Qt::KeepAspectRatio,Qt::SmoothTransformation);
 const bool proxy=exposureDelta!=0 || oldSat!=newSat;
 const double gain=std::exp2(exposureDelta/2.2);
 const double saturation=double(100+newSat)/std::max(1,100+oldSat);
 const bool neutralTone=!tone.contrast&&!tone.brightness&&!tone.highlights&&!tone.shadows&&!tone.whites&&!tone.blacks&&!tone.black&&tone.white==255&&tone.mid==100&&tone.identityCurves();
 const bool neutralColor=!color.warmth&&!color.tint&&!color.vibrance&&!color.mono&&color.hsl==decltype(color.hsl){}&&color.grade==decltype(color.grade){};
 if(!proxy&&neutralTone&&neutralColor&&!grain.amount&&(!cube.n||!strength)){
  if(source.format()!=QImage::Format_RGBX32FPx4){source=source.convertToFormat(QImage::Format_RGBX64);source.setColorSpace(QColorSpace::SRgb);}
  return source;
 }
 if(source.format()==QImage::Format_RGBX32FPx4){
  QImage out=source.copy();
  if(out.isNull())throw std::runtime_error("Cannot allocate float preview");
  ExtendedEditor editor(tone,color,cube,grain,strength/100.);
  auto* pixels=out.bits();const auto stride=out.bytesPerLine();const int w=out.width(),h=out.height();
  parallelRows(w,h,[&](int begin,int end){for(int y=begin;y<end;++y){
   auto row=reinterpret_cast<float*>(pixels+qsizetype(y)*stride);
   for(int x=0;x<w;++x){
    RGB p{row[4*x],row[4*x+1],row[4*x+2]};
    if(proxy)p=draftArt(p,gain,saturation);
    p=editor.apply(p,x,y);
    for(int c=0;c<3;++c){if(!std::isfinite(p[c])||std::abs(p[c])>std::numeric_limits<float>::max())throw std::runtime_error("Nonfinite edited sample");row[4*x+c]=float(p[c]);}
   }
  }},threadLimit);
  return out;
 }
 QImage out=source.convertToFormat(QImage::Format_RGBX64);
 if(out.isNull())throw std::runtime_error("Cannot allocate preview");
 out.setColorSpace(QColorSpace::SRgb);
 ToneTable lut(tone);
 auto* pixels=out.bits();const auto stride=out.bytesPerLine();const int w=out.width(),h=out.height();
 parallelRows(w,h,[&](int begin,int end){for(int y=begin;y<end;++y){
  auto row=reinterpret_cast<QRgba64*>(pixels+qsizetype(y)*stride);
  for(int x=0;x<w;++x){
   auto v=row[x];RGB p{v.red()/65535.,v.green()/65535.,v.blue()/65535.};
   if(proxy)p=draftArt(p,gain,saturation);
   if(!neutralTone)for(int c=0;c<3;++c)p[c]=lut.map(p[c],c);
   else if(proxy)for(auto &channel:p)channel=std::clamp(channel,0.,1.);
   if(!neutralColor)p=color.apply(p);
   p=grain.apply(cube.apply(p,strength/100.),x,y);
   row[x]=QRgba64::fromRgba64(qRound(p[0]*65535),qRound(p[1]*65535),qRound(p[2]*65535),65535);
  }
 }},threadLimit);
 return out;
}

struct DraftPreviewCache {
 qint64 key=0; QImage cached;
 QImage get(const QImage& image){
  if(image.isNull()||qMax(image.width(),image.height())<=900)return image;
  if(cached.isNull()||key!=image.cacheKey()){
   cached=image.scaled(900,900,Qt::KeepAspectRatio,Qt::SmoothTransformation);
   key=image.cacheKey();
  }
  return cached;
 }
};
