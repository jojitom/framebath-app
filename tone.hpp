#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
struct Tone {
 int contrast=0,brightness=0,highlights=0,shadows=0,whites=0,blacks=0,black=0,white=255,mid=100;
 std::array<std::array<int,5>,4> curves{{{{0,64,128,191,255}},{{0,64,128,191,255}},{{0,64,128,191,255}},{{0,64,128,191,255}}}};
 // Custom point curves are optional so legacy five-point edits retain exact linear behavior.
 using Point=std::array<int,2>;
 using Points=std::vector<Point>;
 std::array<Points,4> custom{};
 static constexpr int maxPoints=32;
 static bool valid(const Points& p){
  if(p.size()<2||p.size()>maxPoints||p.front()[0]!=0||p.back()[0]!=255)return false;
  int prev=-1;for(auto v:p){if(v[0]<=prev||v[0]>255||v[1]<0||v[1]>255)return false;prev=v[0];}return true;
 }
 Points points(int c)const{
  if(!custom[c].empty())return custom[c];
  constexpr int xs[]={0,64,128,191,255};Points p;for(int i=0;i<5;++i)p.push_back({xs[i],curves[c][i]});return p;
 }
 bool identityCurves()const{
  constexpr int xs[]={0,64,128,191,255};
  for(int c=0;c<4;++c){if(custom[c].empty()){for(int i=0;i<5;++i)if(curves[c][i]!=xs[i])return false;}else for(auto p:custom[c])if(p[0]!=p[1])return false;}return true;
 }
 void resetCurve(int c){curves[c]=Tone{}.curves[c];custom[c].clear();}
 double endpoint(int c,bool high)const{return (custom[c].empty()?curves[c][high?4:0]:(high?custom[c].back()[1]:custom[c].front()[1]))/255.;}
 double curve(int channel,double x)const{
  x=std::clamp(x,0.,1.);const auto& p=custom[channel];
  if(p.empty()){constexpr double knots[]={0,64./255,128./255,191./255,1};int i=0;while(i<3&&x>knots[i+1])++i;double t=(x-knots[i])/(knots[i+1]-knots[i]);return (curves[channel][i]*(1-t)+curves[channel][i+1]*t)/255.;}
  double u=x*255.;size_t i=0;while(i+2<p.size()&&u>p[i+1][0])++i;
  auto slope=[&](size_t k){return double(p[k+1][1]-p[k][1])/(p[k+1][0]-p[k][0]);};
  auto tangent=[&](size_t k){if(k==0)return slope(0);if(k==p.size()-1)return slope(k-1);double a=slope(k-1),b=slope(k);if(a*b<=0)return 0.;double h0=p[k][0]-p[k-1][0],h1=p[k+1][0]-p[k][0],w1=2*h1+h0,w2=h1+2*h0;return (w1+w2)/(w1/a+w2/b);};
  double h=p[i+1][0]-p[i][0],t=(u-p[i][0])/h,t2=t*t,t3=t2*t;
  double y=(2*t3-3*t2+1)*p[i][1]+(t3-2*t2+t)*h*tangent(i)+(-2*t3+3*t2)*p[i+1][1]+(t3-t2)*h*tangent(i+1);
  // Shape-preserving spline: no overshoot beyond the adjacent control values.
  return std::clamp(y,double(std::min(p[i][1],p[i+1][1])),double(std::max(p[i][1],p[i+1][1])))/255.;
 }
 double map(double x,int channel) const {x=std::clamp(x,0.,1.);double y=x; y+=brightness/100.*.25*4*x*(1-x);y+=shadows/100.*.3*4*x*(1-x)*(1-x);y+=highlights/100.*.3*4*x*x*(1-x);y+=blacks/100.*.2*std::pow(1-x,4);y+=whites/100.*.2*std::pow(x,4);y=(y-.5)*std::pow(2.,contrast/100.)+.5;y=std::clamp((y-black/255.)/(std::max(1,white-black)/255.),0.,1.);y=std::pow(y,100./std::max(1,mid));return curve(channel,curve(0,y));}
};
