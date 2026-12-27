#pragma once
#include "floatimage.hpp"
#include "parallel_rows.hpp"
#include <QImage>
#include <QColorSpace>
#include <QRectF>
#include <QJsonArray>
#include <QJsonDocument>

struct Geometry {
 int turns=0,angle=0; // clockwise quarter-turns, clockwise tenths of a degree
 QRectF crop{0,0,1,1};
 bool identity()const{return turns==0&&angle==0&&crop==QRectF(0,0,1,1);}
 void rotate(int n){
  while(n<0)n+=4;
  for(int i=0;i<n%4;++i){turns=(turns+1)%4;crop=QRectF(1-crop.bottom(),crop.left(),crop.height(),crop.width());}
 }
 QString data()const{return QString::fromUtf8(QJsonDocument(QJsonArray{turns,angle,crop.x(),crop.y(),crop.width(),crop.height()}).toJson(QJsonDocument::Compact));}
 static Geometry fromData(const QString& text){
  Geometry g;auto a=QJsonDocument::fromJson(text.toUtf8()).array();if(a.size()!=6)return g;
  for(auto v:a)if(!v.isDouble()||!std::isfinite(v.toDouble()))return g;
  g.turns=std::clamp(a[0].toInt(),0,3);g.angle=std::clamp(a[1].toInt(),-150,150);
  const double x=std::clamp(a[2].toDouble(),0.,.999),y=std::clamp(a[3].toDouble(),0.,.999);
  g.crop=QRectF(x,y,std::clamp(a[4].toDouble(),.001,1-x),std::clamp(a[5].toDouble(),.001,1-y));
  return g;
 }
};
struct GeometryPlan {
 int sw,sh,ow,oh,bw,bh,left,top,w,h,turns;
 double cs,sn;
 GeometryPlan(QSize source,const Geometry& g):sw(source.width()),sh(source.height()),turns(g.turns){
  if(sw<=0||sh<=0)throw std::runtime_error("Invalid geometry source");
  ow=turns%2?sh:sw;oh=turns%2?sw:sh;
  const double radians=g.angle*3.14159265358979323846/1800.;cs=std::cos(radians);sn=std::sin(radians);
  // Same-as-source aspect, inset to avoid transparent/black corners.
  const double scale=std::min(double(ow)/(std::abs(cs)*ow+std::abs(sn)*oh),double(oh)/(std::abs(sn)*ow+std::abs(cs)*oh));
  bw=std::max(1,int(std::floor(ow*scale+1e-8)));bh=std::max(1,int(std::floor(oh*scale+1e-8)));
  left=std::clamp(int(std::floor(g.crop.left()*bw+1e-8)),0,bw-1);top=std::clamp(int(std::floor(g.crop.top()*bh+1e-8)),0,bh-1);
  const int right=std::clamp(int(std::ceil(g.crop.right()*bw-1e-8)),left+1,bw),bottom=std::clamp(int(std::ceil(g.crop.bottom()*bh-1e-8)),top+1,bh);
  w=right-left;h=bottom-top;
 }
 QSize size()const{return {w,h};}
 QPointF sourcePoint(int x,int y)const{
  const double dx=left+x+.5-bw/2.,dy=top+y+.5-bh/2.;
  const double u=cs*dx+sn*dy+ow/2.-.5,v=-sn*dx+cs*dy+oh/2.-.5;
  switch(turns){case 1:return {v,sh-1-u};case 2:return {sw-1-u,sh-1-v};case 3:return {sw-1-v,u};default:return {u,v};}
 }
 template<class Read> RGB sample(int x,int y,const Read& read)const{
  auto p=sourcePoint(x,y);const double sx=std::clamp(p.x(),0.,double(sw-1)),sy=std::clamp(p.y(),0.,double(sh-1));
  const int x0=int(sx),y0=int(sy),x1=std::min(sw-1,x0+1),y1=std::min(sh-1,y0+1);
  const double fx=sx-x0,fy=sy-y0;
  auto a=read(x0,y0);if(fx==0&&fy==0)return a;
  auto b=read(x1,y0),c=read(x0,y1),d=read(x1,y1);
  for(int k=0;k<3;++k)a[k]=(1-fy)*((1-fx)*a[k]+fx*b[k])+fy*((1-fx)*c[k]+fx*d[k]);
  return a;
 }
};
inline QSize geometrySize(QSize source,const Geometry& g){return source.isEmpty()?source:GeometryPlan(source,g).size();}
inline void applyGeometry(FloatImage& image,const Geometry& g){
 if(g.identity())return;
 GeometryPlan p(QSize(int(image.width),int(image.height)),g);
 std::vector<float> out(size_t(p.w)*p.h*3);
 auto read=[&](int x,int y){auto i=(size_t(y)*image.width+x)*3;return RGB{image.rgb[i],image.rgb[i+1],image.rgb[i+2]};};
 parallelRows(p.w,p.h,[&](int first,int last){for(int y=first;y<last;++y)for(int x=0;x<p.w;++x){auto rgb=p.sample(x,y,read);auto i=(size_t(y)*p.w+x)*3;for(int c=0;c<3;++c)out[i+c]=float(rgb[c]);}});
 image.rgb=std::move(out);image.width=p.w;image.height=p.h;
}
inline QImage applyGeometry(QImage image,const Geometry& g){
 if(image.isNull()||g.identity())return image;
 GeometryPlan p(image.size(),g);
 const bool fp=image.format()==QImage::Format_RGBX32FPx4;
 if(!fp)image=image.convertToFormat(QImage::Format_RGBX64);
 QImage out(p.size(),fp?QImage::Format_RGBX32FPx4:QImage::Format_RGBX64);
 if(image.isNull()||out.isNull())throw std::runtime_error("Cannot allocate geometry preview");
 out.setColorSpace(image.colorSpace());
 auto src=image.constBits();auto dst=out.bits();auto istride=image.bytesPerLine(),ostride=out.bytesPerLine();
 auto read=[&](int x,int y){if(fp){auto row=reinterpret_cast<const float*>(src+y*istride);return RGB{row[4*x],row[4*x+1],row[4*x+2]};}auto v=reinterpret_cast<const QRgba64*>(src+y*istride)[x];return RGB{v.red()/65535.,v.green()/65535.,v.blue()/65535.};};
 parallelRows(p.w,p.h,[&](int first,int last){for(int y=first;y<last;++y)for(int x=0;x<p.w;++x){
  auto rgb=p.sample(x,y,read);
  if(fp){auto row=reinterpret_cast<float*>(dst+y*ostride);for(int c=0;c<3;++c)row[4*x+c]=float(rgb[c]);row[4*x+3]=1;}
  else reinterpret_cast<QRgba64*>(dst+y*ostride)[x]=QRgba64::fromRgba64(qRound(65535*rgb[0]),qRound(65535*rgb[1]),qRound(65535*rgb[2]),65535);
 }});
 return out;
}
