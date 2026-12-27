#pragma once
#include "floatimage.hpp"
#include "icc.hpp"
#include "parallel_rows.hpp"
#include "geometry.hpp"
#include <QImageWriter>
#include <QImage>
#include <QFile>
#include <QColorSpace>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QDir>

enum class ExportFormat { JPEG, TIFF16 };
enum class ExportSpace { SRGB, AdobeRGB, P3, ProPhoto };
struct ExportOptions {ExportFormat format=ExportFormat::JPEG;int quality=95;int maxWidth=0,maxHeight=0;ExportSpace space=ExportSpace::SRGB;int intent=INTENT_RELATIVE_COLORIMETRIC;int ppi=300;};
struct ExportEdits {Tone tone;Color color;Cube cube;Grain grain;int lutStrength=100;bool highPrecision=false;Geometry geometry;};

inline QSize exportSize(uint32_t w,uint32_t h,const ExportOptions& opt){
 if(!w||!h)throw std::runtime_error("Invalid source dimensions");
 if(opt.maxWidth==0&&opt.maxHeight==0)return QSize(int(w),int(h));
 if(opt.maxWidth<=0||opt.maxHeight<=0)throw std::runtime_error("Invalid output dimensions");
 const double scale=std::min({1.,double(opt.maxWidth)/w,double(opt.maxHeight)/h});
 return QSize(std::max(1,int(std::floor(w*scale+.5))),std::max(1,int(std::floor(h*scale+.5))));
}
inline void resizeExport(FloatImage& image,QSize size){
 if(size.width()==int(image.width)&&size.height()==int(image.height))return;
 const int iw=int(image.width),ih=int(image.height),ow=size.width(),oh=size.height();
 if(ow<1||oh<1||ow>iw||oh>ih)throw std::runtime_error("Invalid resize");
 std::vector<float> resized(size_t(ow)*oh*3);
 // Area-weighted box reduction; retains fractional precision until final encoding.
 const double sx=double(iw)/ow,sy=double(ih)/oh;
 parallelRows(ow,oh,[&](int first,int last){
  for(int y=first;y<last;++y){
   const double top=y*sy,bottom=(y+1)*sy;
   for(int x=0;x<ow;++x){
    const double left=x*sx,right=(x+1)*sx;RGB total{};
    for(int iy=int(top);iy<std::min(ih,int(std::ceil(bottom)));++iy){
     const double wy=std::min(bottom,double(iy+1))-std::max(top,double(iy));
     for(int ix=int(left);ix<std::min(iw,int(std::ceil(right)));++ix){
      const double weight=wy*(std::min(right,double(ix+1))-std::max(left,double(ix)));
      const auto i=(size_t(iy)*iw+ix)*3;
      for(int c=0;c<3;++c)total[c]+=weight*image.rgb[i+c];
     }
    }
    const auto j=(size_t(y)*ow+x)*3;
    for(int c=0;c<3;++c)resized[j+c]=float(total[c]/(sx*sy));
   }
  }
 });
 image.rgb=std::move(resized);image.width=ow;image.height=oh;
}
inline void prepareExport(FloatImage& image,const ExportEdits& edits,const ExportOptions& opt){
 if(image.rgb.size()!=size_t(image.width)*image.height*3)throw std::runtime_error("Invalid image buffer");
 if(opt.intent<0||opt.intent>3)throw std::runtime_error("Invalid rendering intent");
 auto src=icc::read(image.icc);
 auto target=icc::make(opt.space==ExportSpace::AdobeRGB?icc::Space::AdobeCompatible:opt.space==ExportSpace::P3?icc::Space::P3:opt.space==ExportSpace::ProPhoto?icc::Space::ProPhoto:icc::Space::SRGB);
 auto work=icc::make(edits.highPrecision?icc::Space::ProPhoto:icc::Space::SRGB);
 icc::convert(image.rgb,src.get(),work.get());
 const ToneTable tone(edits.tone);
 const ExtendedEditor extended(edits.tone,edits.color,edits.cube,edits.grain,edits.lutStrength/100.);
 parallelRows(int(image.width),int(image.height),[&](int first,int last){
  for(int y=first;y<last;++y)for(uint32_t x=0;x<image.width;++x){
   const auto i=(size_t(y)*image.width+x)*3;
   RGB p{image.rgb[i],image.rgb[i+1],image.rgb[i+2]};
   if(edits.highPrecision)p=extended.apply(p,x,y);
   else{
    for(int c=0;c<3;++c)p[c]=tone.map(p[c],c);
    p=edits.color.apply(p);p=edits.grain.apply(edits.cube.apply(p,edits.lutStrength/100.),x,y);
   }
   for(int c=0;c<3;++c){if(!std::isfinite(p[c])||std::abs(p[c])>std::numeric_limits<float>::max())throw std::runtime_error("Nonfinite export pixel");image.rgb[i+c]=float(p[c]);}
  }
 });
 applyGeometry(image,edits.geometry);
 if(edits.highPrecision||opt.space!=ExportSpace::SRGB)icc::convert(image.rgb,work.get(),target.get(),opt.intent);
 image.icc=icc::bytes(target.get());
 resizeExport(image,exportSize(image.width,image.height,opt));
}
inline uint16_t export16(float v){if(!std::isfinite(v))throw std::runtime_error("Nonfinite export pixel");return uint16_t(std::lround(65535.*std::clamp(double(v),0.,1.)));}
inline void writeTiff16(const QString& path,const FloatImage& image,int ppi=300){
 std::unique_ptr<TIFF,decltype(&TIFFClose)> t(TIFFOpen(QFile::encodeName(path).constData(),"w"),TIFFClose);
 if(!t)throw std::runtime_error("Cannot create TIFF");
 if(!TIFFSetField(t.get(),TIFFTAG_IMAGEWIDTH,image.width)||!TIFFSetField(t.get(),TIFFTAG_IMAGELENGTH,image.height)||
    !TIFFSetField(t.get(),TIFFTAG_SAMPLESPERPIXEL,3)||!TIFFSetField(t.get(),TIFFTAG_BITSPERSAMPLE,16)||
    !TIFFSetField(t.get(),TIFFTAG_SAMPLEFORMAT,SAMPLEFORMAT_UINT)||!TIFFSetField(t.get(),TIFFTAG_PHOTOMETRIC,PHOTOMETRIC_RGB)||
    !TIFFSetField(t.get(),TIFFTAG_PLANARCONFIG,PLANARCONFIG_CONTIG)||!TIFFSetField(t.get(),TIFFTAG_ORIENTATION,ORIENTATION_TOPLEFT)||
    !TIFFSetField(t.get(),TIFFTAG_XRESOLUTION,float(ppi))||!TIFFSetField(t.get(),TIFFTAG_YRESOLUTION,float(ppi))||!TIFFSetField(t.get(),TIFFTAG_RESOLUTIONUNIT,RESUNIT_INCH)||
    !TIFFSetField(t.get(),TIFFTAG_COMPRESSION,COMPRESSION_ADOBE_DEFLATE)||!TIFFSetField(t.get(),TIFFTAG_PREDICTOR,PREDICTOR_HORIZONTAL)||
    !TIFFSetField(t.get(),TIFFTAG_ROWSPERSTRIP,TIFFDefaultStripSize(t.get(),0))||
    !TIFFSetField(t.get(),TIFFTAG_ICCPROFILE,uint32_t(image.icc.size()),image.icc.data()))throw std::runtime_error("Cannot set TIFF fields");
 std::vector<uint16_t> row(size_t(image.width)*3);
 for(uint32_t y=0;y<image.height;++y){
  const auto i=size_t(y)*row.size();for(size_t x=0;x<row.size();++x)row[x]=export16(image.rgb[i+x]);
  if(TIFFWriteScanline(t.get(),row.data(),y,0)<0)throw std::runtime_error("TIFF write failed");
 }
 if(!TIFFWriteDirectory(t.get())||!TIFFFlush(t.get()))throw std::runtime_error("TIFF finalization failed");
}
inline void writeJpeg(const QString& path,const FloatImage& image,int quality,int ppi=300){
 QImage out(int(image.width),int(image.height),QImage::Format_RGB888);
 if(out.isNull())throw std::runtime_error("Cannot allocate JPEG");
 auto cs=QColorSpace::fromIccProfile(QByteArray(reinterpret_cast<const char*>(image.icc.data()),qsizetype(image.icc.size())));
 if(!cs.isValid())throw std::runtime_error("Cannot create JPEG color profile");
 out.setColorSpace(cs);out.setDotsPerMeterX(qRound(ppi/0.0254));out.setDotsPerMeterY(qRound(ppi/0.0254));
 for(uint32_t y=0;y<image.height;++y){
  auto row=out.scanLine(int(y));auto i=size_t(y)*image.width*3;
  for(uint32_t x=0;x<image.width*3;++x)row[x]=uchar((uint32_t(export16(image.rgb[i+x]))*255+32767)/65535);
 }
 QImageWriter writer(path,"jpeg");writer.setQuality(std::clamp(quality,1,100));
 if(!writer.write(out))throw std::runtime_error(writer.errorString().toStdString());
}
inline void writeExport(const QString& path,const FloatImage& image,const ExportOptions& opt){
 if(!image.width||!image.height||image.rgb.size()!=size_t(image.width)*image.height*3||image.icc.empty())throw std::runtime_error("Invalid export buffer");
 QFileInfo dest(path);if(dest.exists()||dest.isSymLink())throw std::runtime_error("Output already exists; choose a different filename");
 QTemporaryFile temp(dest.absolutePath()+"/.framebath-export-XXXXXX");
 if(!temp.open())throw std::runtime_error("Cannot create temporary output");
 const QString temporary=temp.fileName();temp.close();
 if(opt.ppi<1||opt.ppi>1200)throw std::runtime_error("Invalid print resolution");
 if(opt.format==ExportFormat::TIFF16)writeTiff16(temporary,image,opt.ppi);else writeJpeg(temporary,image,opt.quality,opt.ppi);
 // QFile::rename refuses an existing destination; temporary file is in the same directory.
 if(!QFile::rename(temporary,dest.absoluteFilePath()))throw std::runtime_error("Cannot publish output; check filename and permissions");
}
