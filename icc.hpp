#pragma once
#include <lcms2.h>
#include <vector>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <string>
#include <limits>
namespace icc {
using Profile=std::unique_ptr<void,decltype(&cmsCloseProfile)>;
using Transform=std::unique_ptr<void,decltype(&cmsDeleteTransform)>;
inline Profile checked(cmsHPROFILE p){if(!p)throw std::runtime_error("ICC profile creation failed");return Profile(p,cmsCloseProfile);}
inline Profile read(const std::vector<unsigned char>& b){if(b.empty()||b.size()>16*1024*1024)throw std::runtime_error("Missing or oversized ICC profile");return checked(cmsOpenProfileFromMem(b.data(),cmsUInt32Number(b.size())));}
inline std::vector<unsigned char> bytes(cmsHPROFILE p){cmsUInt32Number n=0;if(!cmsSaveProfileToMem(p,nullptr,&n)||!n)throw std::runtime_error("Cannot serialize ICC");std::vector<unsigned char>b(n);if(!cmsSaveProfileToMem(p,b.data(),&n))throw std::runtime_error("Cannot serialize ICC");b.resize(n);return b;}
enum class Space { SRGB, AdobeCompatible, ProPhoto, P3, Rec2020, LinearWide };
inline Profile make(Space s){if(s==Space::SRGB)return checked(cmsCreate_sRGBProfile());cmsCIExyY w{.3127,.3290,1};cmsCIExyYTRIPLE p{{.64,.33,1},{.21,.71,1},{.15,.06,1}};double gamma=563./256.;int type=1;double params[7]={gamma};
 if(s==Space::ProPhoto||s==Space::LinearWide){w={.3457,.3585,1};p={{.7347,.2653,1},{.1596,.8404,1},{.0366,.0001,1}};if(s==Space::LinearWide){params[0]=1;}else{type=4;params[0]=1.8;params[1]=1;params[2]=0;params[3]=1./16;params[4]=1./32;}}
 if(s==Space::P3){p={{.68,.32,1},{.265,.69,1},{.15,.06,1}};type=4;params[0]=2.4;params[1]=1./1.055;params[2]=.055/1.055;params[3]=1./12.92;params[4]=.04045;}
 if(s==Space::Rec2020){p={{.708,.292,1},{.170,.797,1},{.131,.046,1}};type=4;const double alpha=1.09929682680944,beta=.018053968510807;params[0]=1/.45;params[1]=1/alpha;params[2]=(alpha-1)/alpha;params[3]=1/4.5;params[4]=4.5*beta;}
 std::unique_ptr<cmsToneCurve,decltype(&cmsFreeToneCurve)> curve(cmsBuildParametricToneCurve(nullptr,type,params),cmsFreeToneCurve);if(!curve)throw std::runtime_error("Cannot create transfer curve");cmsToneCurve* curves[]={curve.get(),curve.get(),curve.get()};auto profile=checked(cmsCreateRGBProfile(&w,&p,curves));
 if(s==Space::AdobeCompatible){
  std::unique_ptr<cmsMLU,decltype(&cmsMLUfree)> name(cmsMLUalloc(nullptr,1),cmsMLUfree);
  if(!name||!cmsMLUsetASCII(name.get(),"en","US","Adobe RGB (1998)-compatible RGB")||!cmsWriteTag(profile.get(),cmsSigProfileDescriptionTag,name.get()))throw std::runtime_error("Cannot name Adobe-compatible profile");
 }
 return profile;}
inline void rgb(cmsHPROFILE p){if(cmsGetColorSpace(p)!=cmsSigRgbData)throw std::runtime_error("Expected RGB ICC profile");}
inline void convert(std::vector<float>& pixels,cmsHPROFILE src,cmsHPROFILE dst,int intent=INTENT_RELATIVE_COLORIMETRIC){rgb(src);rgb(dst);if(pixels.size()%3||pixels.size()/3>std::numeric_limits<cmsUInt32Number>::max())throw std::runtime_error("Invalid RGB buffer");if(intent<0||intent>3)throw std::runtime_error("Invalid rendering intent");Transform t(cmsCreateTransform(src,TYPE_RGB_FLT,dst,TYPE_RGB_FLT,intent,cmsFLAGS_NOOPTIMIZE|cmsFLAGS_NOCACHE),cmsDeleteTransform);if(!t)throw std::runtime_error("Cannot create ICC transform");cmsDoTransform(t.get(),pixels.data(),pixels.data(),cmsUInt32Number(pixels.size()/3));for(float v:pixels)if(!std::isfinite(v))throw std::runtime_error("Nonfinite ICC result");}
inline std::vector<float> proof(const std::vector<float>& pixels,cmsHPROFILE src,cmsHPROFILE monitor,cmsHPROFILE printer,int intent,bool gamut){rgb(src);rgb(monitor);if(pixels.size()%3||pixels.size()/3>std::numeric_limits<cmsUInt32Number>::max())throw std::runtime_error("Invalid RGB buffer");if(intent<0||intent>3)throw std::runtime_error("Invalid rendering intent");auto ctx=cmsCreateContext(nullptr,nullptr);if(!ctx)throw std::runtime_error("Cannot create ICC context");struct Guard{cmsContext c;~Guard(){cmsDeleteContext(c);}} guard{ctx};cmsUInt16Number alarm[cmsMAXCHANNELS]={65535,0,65535};cmsSetAlarmCodesTHR(ctx,alarm);Transform t(cmsCreateProofingTransformTHR(ctx,src,TYPE_RGB_FLT,monitor,TYPE_RGB_FLT,printer,INTENT_RELATIVE_COLORIMETRIC,intent,cmsFLAGS_SOFTPROOFING|(gamut?cmsFLAGS_GAMUTCHECK:0)|cmsFLAGS_NOOPTIMIZE),cmsDeleteTransform);if(!t)throw std::runtime_error("Cannot create proof transform");std::vector<float> out(pixels.size());cmsDoTransform(t.get(),pixels.data(),out.data(),cmsUInt32Number(pixels.size()/3));if(gamut)for(size_t i=0;i<out.size();i+=3)if(out[i]<0&&out[i+1]<0&&out[i+2]<0){out[i]=1;out[i+1]=0;out[i+2]=1;}return out;}
}
