#pragma once
#include <array>
#include <algorithm>
#include <cmath>
using RGB=std::array<double,3>;
struct Color {
 int warmth=0,tint=0,vibrance=0,mono=0;
 std::array<int,3> mixer{21,72,7};
 std::array<std::array<int,3>,6> hsl{};
 std::array<std::array<int,2>,3> grade{};
 // Hue-dependent B&W brightness offsets (R,Y,G,C,B,M); zero preserves the legacy RGB mixer.
 std::array<int,6> bwRanges{};
 static double luma(RGB p){return .2126*p[0]+.7152*p[1]+.0722*p[2];}
 static RGB hue(double h){h-=std::floor(h);return {std::clamp(std::abs(h*6-3)-1,0.,1.),std::clamp(2-std::abs(h*6-2),0.,1.),std::clamp(2-std::abs(h*6-4),0.,1.)};}
 double monochromeValue(RGB p)const{
  double y=0;for(int k=0;k<3;++k)y+=p[k]*mixer[k]/100.;
  if(bwRanges==decltype(bwRanges){})return y;
  RGB q=p;for(auto& v:q)v=std::clamp(v,0.,1.);
  double hi=*std::max_element(q.begin(),q.end()),lo=*std::min_element(q.begin(),q.end()),d=hi-lo;
  if(d<=1e-9)return y;
  double h=hi==q[0]?(q[1]-q[2])/d:hi==q[1]?2+(q[2]-q[0])/d:4+(q[0]-q[1])/d;
  h/=6;h-=std::floor(h);
  double pos=h*6;int i=int(pos)%6,j=(i+1)%6;double f=pos-std::floor(pos);
  // Weight by chroma: neutral grays remain unchanged and sector borders blend.
  return y+d*((1-f)*bwRanges[i]+f*bwRanges[j])/200.;
 }
 RGB apply(RGB p)const{
  if(warmth==0&&tint==0&&vibrance==0&&!mono&&hsl==decltype(hsl){}&&grade==decltype(grade){})return p;
  p[0]*=std::exp2(warmth/200.+tint/400.);p[1]*=std::exp2(-tint/200.);p[2]*=std::exp2(-warmth/200.+tint/400.);for(auto &v:p)v=std::clamp(v,0.,1.);
  double hi=*std::max_element(p.begin(),p.end()),lo=*std::min_element(p.begin(),p.end()),d=hi-lo,l=(hi+lo)/2,h=0,s=0;
  if(d>1e-9){s=d/(1-std::abs(2*l-1));if(hi==p[0])h=(p[1]-p[2])/d;else if(hi==p[1])h=2+(p[2]-p[0])/d;else h=4+(p[0]-p[1])/d;h/=6;h-=std::floor(h);}
  double pos=h*6;int i=int(pos)%6,j=(i+1)%6;double f=pos-std::floor(pos);auto adj=[&](int k){return (1-f)*hsl[i][k]+f*hsl[j][k];};
  if(d>1e-9){h+=adj(0)/360.;s=std::clamp(s*(1+adj(1)/100.)+vibrance/100.*s*(1-s),0.,1.);l=std::clamp(l+adj(2)/100.*.5,0.,1.);auto c=hue(h);double chroma=(1-std::abs(2*l-1))*s;for(int k=0;k<3;++k)p[k]=l+chroma*(c[k]-.5);}
  if(mono){double y=monochromeValue(p);p={y,y,y};}
  double y=std::clamp(luma(p),0.,1.);double w[]={std::max(0.,1-2*y),1-std::abs(2*y-1),std::max(0.,2*y-1)};
  for(int n=0;n<3;++n){auto c=hue(grade[n][0]/360.);double m=luma(c);for(int k=0;k<3;++k)p[k]+=w[n]*grade[n][1]/100.*.25*(c[k]-m);}
  for(auto &v:p)v=std::clamp(v,0.,1.);return p;
 }
};
