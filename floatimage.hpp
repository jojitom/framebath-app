#pragma once
#include <tiffio.h>
#include <vector>
#include <memory>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>
#include "precision.hpp"
#include "extended.hpp"
struct FloatImage {
 uint32_t width=0,height=0; uint16_t sourceBits=0; std::vector<float> rgb; std::vector<unsigned char> icc;
 static FloatImage read(const std::string& path){
  std::unique_ptr<TIFF,decltype(&TIFFClose)> t(TIFFOpen(path.c_str(),"r"),TIFFClose); if(!t)throw std::runtime_error("Cannot open TIFF");
  FloatImage a; uint16_t samples=0,format=0,planar=0,photo=0,orientation=0;
  TIFFGetField(t.get(),TIFFTAG_IMAGEWIDTH,&a.width); TIFFGetField(t.get(),TIFFTAG_IMAGELENGTH,&a.height);
  TIFFGetFieldDefaulted(t.get(),TIFFTAG_BITSPERSAMPLE,&a.sourceBits); TIFFGetFieldDefaulted(t.get(),TIFFTAG_SAMPLEFORMAT,&format); TIFFGetFieldDefaulted(t.get(),TIFFTAG_SAMPLESPERPIXEL,&samples); TIFFGetFieldDefaulted(t.get(),TIFFTAG_PLANARCONFIG,&planar); TIFFGetFieldDefaulted(t.get(),TIFFTAG_PHOTOMETRIC,&photo); TIFFGetFieldDefaulted(t.get(),TIFFTAG_ORIENTATION,&orientation);
  if(!a.width||!a.height||uint64_t(a.width)*a.height>150000000||samples!=3||planar!=PLANARCONFIG_CONTIG||photo!=PHOTOMETRIC_RGB||orientation!=ORIENTATION_TOPLEFT||TIFFIsTiled(t.get())||!((a.sourceBits==16&&format==SAMPLEFORMAT_UINT)||(a.sourceBits==32&&format==SAMPLEFORMAT_IEEEFP))) throw std::runtime_error("Expected top-left strip RGB TIFF: 16-bit unsigned or 32-bit float");
  uint32_t n=0; void* p=nullptr; if(TIFFGetField(t.get(),TIFFTAG_ICCPROFILE,&n,&p)&&n&&n<=16*1024*1024)a.icc.assign(static_cast<unsigned char*>(p),static_cast<unsigned char*>(p)+n);
  size_t count=size_t(a.width)*3; auto bytes=TIFFScanlineSize(t.get()); if(bytes!=tmsize_t(count*(a.sourceBits/8)))throw std::runtime_error("Unexpected TIFF row size");
  std::vector<unsigned char> row(bytes); a.rgb.resize(count*a.height);
  for(uint32_t y=0;y<a.height;++y){if(TIFFReadScanline(t.get(),row.data(),y)<0)throw std::runtime_error("TIFF read failed"); for(size_t x=0;x<count;++x){float f;if(a.sourceBits==16){uint16_t v;std::memcpy(&v,row.data()+x*2,2);f=v/65535.f;}else std::memcpy(&f,row.data()+x*4,4);if(!std::isfinite(f))throw std::runtime_error("Nonfinite TIFF sample");a.rgb[y*count+x]=f;}}
  return a;
 }
 void edit(const Tone& tone,const Color& color,const Cube& cube,const Grain& grain,double strength){
  ExtendedEditor editor(tone,color,cube,grain,strength);
  for(uint32_t y=0;y<height;++y)for(uint32_t x=0;x<width;++x){auto i=(size_t(y)*width+x)*3;auto p=editor.apply({rgb[i],rgb[i+1],rgb[i+2]},x,y);for(int c=0;c<3;++c){if(!std::isfinite(p[c])||std::abs(p[c])>std::numeric_limits<float>::max())throw std::runtime_error("Nonfinite edited sample");rgb[i+c]=float(p[c]);}}
 }
};
