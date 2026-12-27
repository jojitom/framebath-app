#include "geometry.hpp"
#include <cassert>
int main(){
 Geometry g;QImage image(4,2,QImage::Format_RGBX64);
 for(int y=0;y<2;++y){auto row=reinterpret_cast<QRgba64*>(image.scanLine(y));for(int x=0;x<4;++x)row[x]=QRgba64::fromRgba64(1000*(y*4+x+1),0,0,65535);}
 assert(applyGeometry(image,g)==image);
 g.rotate(1);auto rotated=applyGeometry(image,g);assert(rotated.size()==QSize(2,4));
 auto row=reinterpret_cast<const QRgba64*>(rotated.constScanLine(0));assert(row[0].red()==5000&&row[1].red()==1000);
 g.rotate(-1);assert(g.turns==0);assert(applyGeometry(image,g)==image);
 g.crop=QRectF(.25,0,.5,1);auto cropped=applyGeometry(image,g);assert(cropped.size()==QSize(2,2));
 assert(reinterpret_cast<const QRgba64*>(cropped.constScanLine(0))[0].red()==2000);
 g.rotate(1);assert(geometrySize(image.size(),g)==QSize(2,2));
 auto saved=Geometry::fromData(g.data());assert(saved.turns==g.turns&&saved.crop==g.crop);
 assert(Geometry::fromData("bad").identity());
 FloatImage f;f.width=80;f.height=40;f.rgb.resize(80*40*3);
 for(size_t i=0;i<f.rgb.size();i+=3){f.rgb[i]=1.25f;f.rgb[i+1]=-.2f;f.rgb[i+2]=.5f;}
 g=Geometry{};g.angle=150;auto expected=geometrySize(QSize(80,40),g);assert(expected.width()<80&&expected.height()<40);
 applyGeometry(f,g);assert(QSize(int(f.width),int(f.height))==expected);
 for(size_t i=0;i<f.rgb.size();i+=3){assert(std::abs(f.rgb[i]-1.25f)<1e-6&&std::abs(f.rgb[i+1]+.2f)<1e-6);}
 QImage fp(80,40,QImage::Format_RGBX32FPx4);
 for(int y=0;y<40;++y){auto r=reinterpret_cast<float*>(fp.scanLine(y));for(int x=0;x<80;++x){r[4*x]=1.25f;r[4*x+1]=-.2f;r[4*x+2]=.5f;r[4*x+3]=1;}}
 auto fo=applyGeometry(fp,g);assert(fo.size()==expected&&fo.format()==QImage::Format_RGBX32FPx4);assert(reinterpret_cast<const float*>(fo.constBits())[0]==f.rgb[0]);
}
