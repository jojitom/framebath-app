#include "gpu_preview.hpp"
#include <QCoreApplication>
#include <cassert>
#include <iostream>
static void compare(const QImage& cpu,const QImage& gpu,int limit){
 assert(!gpu.isNull());assert(cpu.size()==gpu.size());
 int maxDiff=0;
 for(int y=0;y<gpu.height();++y){auto c=reinterpret_cast<const QRgba64*>(cpu.constScanLine(y));auto g=reinterpret_cast<const QRgba64*>(gpu.constScanLine(y));for(int x=0;x<gpu.width();++x){maxDiff=std::max({maxDiff,std::abs(int(c[x].red())-int(g[x].red())),std::abs(int(c[x].green())-int(g[x].green())),std::abs(int(c[x].blue())-int(g[x].blue()))});}}
 std::cout<<"Maximum 16-bit difference: "<<maxDiff<<" / 65535\n";assert(maxDiff<=limit);
}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);GpuPreview backend;
 QImage source(192,128,QImage::Format_RGBX64);
 for(int y=0;y<source.height();++y){auto p=reinterpret_cast<QRgba64*>(source.scanLine(y));for(int x=0;x<source.width();++x){p[x]=QRgba64::fromRgba64((x*331+y*23)%65536,(x*45+y*499)%65536,(x*541+y*137)%65536,65535);}}
 Tone t;t.contrast=30;t.highlights=-20;t.shadows=15;t.mid=110;t.curves[2][2]=135;t.custom[0]={{0,0},{70,52},{160,190},{255,255}};
 Color c;Cube l;Grain g;
 auto gpu=backend.edit(source,t,c,l,g,100,.5,0,20,true);
 if(gpu.isNull())std::cerr<<"OpenCL initialization failed: "<<backend.diagnostic().toStdString()<<"\n";
 assert(!gpu.isNull());compare(editPreview(source,t,c,l,g,100,false,.5,0,20,1),gpu,8);
 c.warmth=25;c.tint=-20;c.vibrance=35;c.hsl[2][1]=-25;c.hsl[4][0]=30;c.grade[1]={220,30};g.amount=30;g.colored=true;
 l.n=2;for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x)l.data.push_back({x*.9+.03,y*.85+.07,z*.8+.1});
 gpu=backend.edit(source,t,c,l,g,75,0,0,0,true);compare(editPreview(source,t,c,l,g,75,false,0,0,0,1),gpu,64);
 c.mono=true;gpu=backend.edit(source,t,c,l,g,75,0,0,0,true);compare(editPreview(source,t,c,l,g,75,false,0,0,0,1),gpu,64);
 c=Color{};c.mono=1;c.bwRanges={3,-3,-20,-10,30,35};g=Grain{};g.amount=45;g.size=50;l=Cube{};
 gpu=backend.edit(source,t,c,l,g,100,0,0,0,true);compare(editPreview(source,t,c,l,g,100,false,0,0,0,1),gpu,64);
 QImage replacement=source.copy();replacement.fill(Qt::blue);gpu=backend.edit(replacement,t,c,l,g,75,0,0,0,true);compare(editPreview(replacement,t,c,l,g,75,false,0,0,0,1),gpu,64);
 QImage fp(1,1,QImage::Format_RGBX32FPx4);assert(backend.edit(fp,t,c,l,g,75,0,0,0,true).isNull());
}
