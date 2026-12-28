#pragma once
#include "edit_codec.hpp"

// Native Framebath interpretations of the public, MIT-licensed HP5 styles.
// Source parameters and approximations are described in docs/hp5-presets.md.
namespace filmPreset {
enum class HP5 { Minus, Standard, Plus };
inline QString name(HP5 variant){
 switch(variant){case HP5::Minus:return "Ilford HP5 −";case HP5::Plus:return "Ilford HP5 +";default:return "Ilford HP5";}
}
inline QString description(HP5 variant){
 switch(variant){
 case HP5::Minus:return "Firm blacks · lightest grain";
 case HP5::Plus:return "Lifted blacks · a little more grain · softer white point";
 default:return "Slightly lifted blacks · light grain";
 }
}
inline Tone hp5Tone(HP5 variant){
 Tone reference;
 switch(variant){
 case HP5::Minus:reference.custom[0]={{0,0},{255,255}};break;
 case HP5::Plus:reference.custom[0]={{0,34},{114,126},{200,205},{255,251}};break;
 default:reference.custom[0]={{0,10},{255,255}};break;
 }
 // Approximate the three neutral color-balance gains with a gentle,
 // endpoint-preserving luminance adjustment; C1's transfer function is unknown.
 auto response=[&](double x){
  double weights[]={std::max(0.,1-2*x),1-std::abs(2*x-1),std::max(0.,2*x-1)};
  constexpr double gain[]={.875,1.111111,.9375};
  double shift=0;for(int z=0;z<3;++z)shift+=weights[z]*(gain[z]-1);
  double y=reference.curve(0,std::clamp(x+2*x*(1-x)*shift,0.,1.));
  // The shared source luminance curve is nearly linear. Compose its knots
  // (linear approximation) with the master curve and source target white.
  constexpr double yk[]={0.,.2,.3975,.5965,.7965,1.};
  double u=y*5;int i=std::min(4,int(u));double f=u-i;
  return ((1-f)*yk[i]+f*yk[i+1])*.991715;
 };
 Tone t;
 t.shadows=8;t.highlights=-3; // approximate shared recovery controls
 std::vector<int> xs{0,255};
 for(int x=16;x<255;x+=16)xs.push_back(x);
 if(variant==HP5::Plus){xs.push_back(114);xs.push_back(200);}
 std::sort(xs.begin(),xs.end());
 xs.erase(std::unique(xs.begin(),xs.end()),xs.end());
 for(auto x:xs)t.custom[0].push_back({x,qBound(0,qRound(255*response(x/255.)),255)});
 return t;
}
inline Color hp5Color(){
 Color c;c.mono=1;
 // Source sector adjustments +2.5,-2.5,-20,-10,+30,+35,
 // rounded to Framebath's integer control precision.
 c.bwRanges={3,-3,-20,-10,30,35};
 return c;
}
inline Grain hp5Grain(HP5 variant){
 // Fine, light grain chosen by eye, not the source styles' 40/45/50 at size 50.
 Grain g;g.amount=variant==HP5::Minus?10:variant==HP5::Plus?14:12;
 g.size=0;g.rough=20;g.colored=false;return g;
}
inline QJsonObject hp5(HP5 variant){
 auto g=hp5Grain(variant);
 auto creative=QJsonObject{{"amount",g.amount},{"size",g.size},{"roughness",g.rough},{"colored",false},{"lut",""},{"strength",100}};
 // Only tone/color/creative change; exposure, saturation, crop and ratings are retained.
 return {{"tone",encodeTone(hp5Tone(variant))},{"color",encodeColor(hp5Color())},
         {"creative",QString::fromUtf8(QJsonDocument(creative).toJson(QJsonDocument::Compact))}};
}
}
