#pragma once
#include "creative.hpp"
#include "precision.hpp"
// Rendered RGB, not scene-linear. Extended values are intentionally retained.
struct ExtendedEditor {
 Tone tone; Color color; const Cube& cube; Grain grain; double strength;
 bool tonal, chromatic;
 double contrastGain, redGain, greenGain, blueGain;
 ExtendedEditor(const Tone& t,const Color& c,const Cube& l,const Grain& g,double s):tone(t),color(c),cube(l),grain(g),strength(s),tonal(t.contrast||t.brightness||t.highlights||t.shadows||t.whites||t.blacks||t.black||t.white!=255||t.mid!=100||!t.identityCurves()),chromatic(c.vibrance||c.hsl!=decltype(c.hsl){}),contrastGain(std::exp2(t.contrast/100.)),redGain(std::exp2(c.warmth/200.+c.tint/400.)),greenGain(std::exp2(-c.tint/200.)),blueGain(std::exp2(-c.warmth/200.+c.tint/400.)){}
 static double curve(const Tone& t,int c,double x){
  
  // Unit-slope continuation avoids flattening headroom at the curve endpoints.
  if(x<0)return x+t.endpoint(c,false);
  if(x>1)return x+(t.endpoint(c,true)-1);
  return t.curve(c,x);
 }
 double map(double x,int c)const{
  if(!tonal)return x;
  double u=std::clamp(x,0.,1.),v=1-u;
  double y=x+tone.brightness/100.*u*v+tone.shadows/100.*1.2*u*v*v+tone.highlights/100.*1.2*u*u*v+tone.blacks/100.*.2*v*v*v*v+tone.whites/100.*.2*u*u*u*u;
  y=(y-.5)*contrastGain+.5;
  y=(y-tone.black/255.)/(std::max(1,tone.white-tone.black)/255.);
  if(tone.mid!=100 && y>0 && y<1)y=std::pow(y,100./std::max(1,tone.mid));
  return curve(tone,c+1,curve(tone,0,y));
 }
 RGB apply(RGB p,uint32_t x,uint32_t y)const{
  for(int c=0;c<3;++c)p[c]=map(p[c],c);
  p[0]*=redGain;p[1]*=greenGain;p[2]*=blueGain;
  if(chromatic){
   // HSL is bounded by definition. Apply its delta to the unbounded sample.
   RGB proxy=p;for(auto& v:proxy)v=std::clamp(v,0.,1.);
   Color h;h.hsl=color.hsl;h.vibrance=color.vibrance;auto q=h.apply(proxy);
   for(int c=0;c<3;++c)p[c]+=q[c]-proxy[c];
  }
  if(color.mono){double l=color.monochromeValue(p);p={l,l,l};}
  double l=std::clamp(Color::luma(p),0.,1.);double weights[]={std::max(0.,1-2*l),1-std::abs(2*l-1),std::max(0.,2*l-1)};
  for(int n=0;n<3;++n)if(color.grade[n][1]){auto h=Color::hue(color.grade[n][0]/360.);double m=Color::luma(h);for(int c=0;c<3;++c)p[c]+=weights[n]*color.grade[n][1]/100.*.25*(h[c]-m);}
  if(cube.n&&strength){RGB proxy=p;for(int c=0;c<3;++c)proxy[c]=std::clamp(p[c],cube.lo[c],cube.hi[c]);auto q=cube.sample(proxy);for(int c=0;c<3;++c)p[c]+=strength*(q[c]-proxy[c]);}
  if(grain.amount)for(int c=0;c<3;++c)p[c]+=grain.delta(x,y,c);
  return p;
 }
};
