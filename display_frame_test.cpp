#include "display_frame.hpp"
#include <cassert>
int main(){
 QImage original(3,1,QImage::Format_RGB32);original.setColorSpace(QColorSpace::SRgb);
 original.setPixel(0,0,qRgb(255,255,255));original.setPixel(1,0,qRgb(0,0,0));original.setPixel(2,0,qRgb(80,130,200));
 DisplayOptions options;options.clip=true;
 auto frame=makeDisplayFrame(original,options);
 assert(frame.pixels.pixel(0,0)==qRgb(255,60,60));assert(frame.pixels.pixel(1,0)==qRgb(55,100,255));
 assert(frame.scope.pixel(0,0)==qRgb(255,255,255));assert(frame.scope.pixel(1,0)==qRgb(0,0,0));
 assert(frame.pixels.pixel(2,0)==original.pixel(2,0));assert(original.pixel(0,0)==qRgb(255,255,255));
 options.clip=false;options.monitorSpace=QColorSpace::AdobeRgb;
 frame=makeDisplayFrame(original,options);
 assert(frame.pixels==displayConvert(original,options.monitorSpace).convertToFormat(QImage::Format_RGB32));
 options.proofEnabled=true;
 bool failed=false;try{makeDisplayFrame(original,options);}catch(const std::runtime_error&){failed=true;}assert(failed);
}
