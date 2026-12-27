#pragma once
#include "display.hpp"
#include "icc.hpp"
#include <QImage>

struct DisplayOptions {
 QColorSpace monitorSpace{QColorSpace::SRgb};
 std::vector<unsigned char> proofProfile;
 bool clip=false,proofEnabled=false,gamutEnabled=false;
 int proofIntent=INTENT_RELATIVE_COLORIMETRIC;
};
struct DisplayFrame {QImage pixels,scope;};

// Pure image processing: no GUI state or QPixmap access in the worker.
inline DisplayFrame makeDisplayFrame(QImage display,const DisplayOptions& options){
 if(display.isNull())return {};
 const auto& monitorSpace=options.monitorSpace;const auto& proofProfile=options.proofProfile;
 const bool proofEnabled=options.proofEnabled,gamutEnabled=options.gamutEnabled;
 const int proofIntent=options.proofIntent;
 auto scopeImage=displayConvert(display.scaled(QSize(600,600).boundedTo(display.size()),Qt::KeepAspectRatio,Qt::SmoothTransformation),QColorSpace(QColorSpace::SRgb)).convertToFormat(QImage::Format_RGB32);if(options.clip){display=displayConvert(display,QColorSpace(QColorSpace::SRgb)).convertToFormat(QImage::Format_RGB32);display.setColorSpace(QColorSpace::SRgb);for(int y=0;y<display.height();++y){auto r=reinterpret_cast<QRgb*>(display.scanLine(y));for(int x=0;x<display.width();++x){auto v=r[x];if(qMax(qRed(v),qMax(qGreen(v),qBlue(v)))>=255)r[x]=qRgb(255,60,60);else if(qMax(qRed(v),qMax(qGreen(v),qBlue(v)))<=0)r[x]=qRgb(55,100,255);}}}QImage converted;if(proofEnabled&&proofProfile.empty())throw std::runtime_error("Load a proof ICC profile first");if(proofEnabled&&!proofProfile.empty()){auto srcBytes=display.colorSpace().isValid()?display.colorSpace().iccProfile():QColorSpace(QColorSpace::SRgb).iccProfile();auto dstBytes=monitorSpace.iccProfile();auto src=icc::read(std::vector<unsigned char>(srcBytes.begin(),srcBytes.end()));auto dst=icc::read(std::vector<unsigned char>(dstBytes.begin(),dstBytes.end()));auto pr=icc::read(proofProfile);auto f=display.convertToFormat(QImage::Format_RGBX32FPx4);std::vector<float> p(size_t(f.width())*f.height()*3);for(int y=0;y<f.height();++y){auto row=reinterpret_cast<const float*>(f.constScanLine(y));for(int x=0;x<f.width();++x)for(int c=0;c<3;++c)p[(size_t(y)*f.width()+x)*3+c]=row[x*4+c];}auto out=icc::proof(p,src.get(),dst.get(),pr.get(),proofIntent,gamutEnabled);converted=QImage(f.size(),QImage::Format_RGB32);if(converted.isNull())throw std::runtime_error("Cannot allocate proof preview");converted.setColorSpace(monitorSpace);for(int y=0;y<f.height();++y){auto row=reinterpret_cast<QRgb*>(converted.scanLine(y));for(int x=0;x<f.width();++x){auto i=(size_t(y)*f.width()+x)*3;auto v=[&](int c){return qRound(255*std::clamp(out[i+c],0.f,1.f));};row[x]=qRgb(v(0),v(1),v(2));}}}else converted=displayConvert(display,monitorSpace);
 if(converted.isNull())throw std::runtime_error("Display conversion failed");
 return {converted.convertToFormat(QImage::Format_RGB32),scopeImage};
}
