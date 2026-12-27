#include "preview.hpp"
#include <cassert>
int main(){
 QImage source(1200,600,QImage::Format_RGBX64);source.fill(QColor::fromRgbF(.2,.4,.6));source.setColorSpace(QColorSpace::SRgb);
 Tone tone;Color color;Cube cube;Grain grain;
 auto exact=editPreview(source,tone,color,cube,grain,100,false,0,0,0);
 assert(exact==source);
 auto fast=editPreview(source,tone,color,cube,grain,100,true,0,0,0);
 assert(fast.size()==QSize(900,450));
 auto brighter=editPreview(source,tone,color,cube,grain,100,true,1,0,0);
 assert(brighter.pixelColor(10,10).redF()>source.pixelColor(10,10).redF());
 auto gray=editPreview(source,tone,color,cube,grain,100,true,0,0,-100);
 assert(gray.pixelColor(10,10).red()==gray.pixelColor(10,10).green());
 tone.contrast=30;
 auto edited=editPreview(source,tone,color,cube,grain,100,false,0,0,0);
 assert(edited.size()==source.size());assert(edited!=source);
 QImage f(1,1,QImage::Format_RGBX32FPx4);f.setColorSpace(QColorSpace::SRgb);
 auto p=reinterpret_cast<float*>(f.bits());p[0]=1.25f;p[1]=.4f;p[2]=-.1f;p[3]=1;
 tone=Tone{};color.warmth=20;
 auto floatEdited=editPreview(f,tone,color,cube,grain,100,false,0,0,0);
 auto result=reinterpret_cast<const float*>(floatEdited.constBits());
 assert(floatEdited.format()==QImage::Format_RGBX32FPx4);assert(result[0]>1.25f&&result[2]<0);
 assert(reinterpret_cast<const float*>(f.constBits())[0]==1.25f);

 // Multiple threads must produce identical integer pixels, grain and float results.
 tone.contrast=25; color.vibrance=35; color.hsl[2][1]=20; grain.amount=30;grain.colored=true;
 auto serial=editPreview(source,tone,color,cube,grain,100,false,0,0,0,1);
 auto parallel=editPreview(source,tone,color,cube,grain,100,false,0,0,0,4);
 assert(serial==parallel);
 QImage bigFloat(800,600,QImage::Format_RGBX32FPx4);
 bigFloat.setColorSpace(QColorSpace::SRgb);
 for(int y=0;y<bigFloat.height();++y){auto row=reinterpret_cast<float*>(bigFloat.scanLine(y));for(int x=0;x<bigFloat.width();++x){row[x*4]=1.25f;row[x*4+1]=.4f;row[x*4+2]=-.1f;row[x*4+3]=1.f;}}
 auto fs=editPreview(bigFloat,tone,color,cube,grain,100,false,0,0,0,1);
 auto fp=editPreview(bigFloat,tone,color,cube,grain,100,false,0,0,0,4);
 assert(fs==fp);
 assert(fs.format()==QImage::Format_RGBX32FPx4);
 DraftPreviewCache cache;
 auto proxy1=cache.get(source),proxy2=cache.get(source);
 assert(proxy1.cacheKey()==proxy2.cacheKey());
 QImage replaced=source.copy();replaced.fill(Qt::black);
 auto proxy3=cache.get(replaced);assert(proxy3.cacheKey()!=proxy1.cacheKey());
}
