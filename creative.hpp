#pragma once
#include "color.hpp"
#include <vector>
#include <sstream>
#include <string>
#include <cstdint>
#include <stdexcept>
struct Cube {
 int n=0; RGB lo{0,0,0},hi{1,1,1}; std::vector<RGB> data;
 static Cube read(std::istream &in){Cube c;std::string line;while(std::getline(in,line)){line=line.substr(0,line.find('#'));std::istringstream s(line);std::string t;if(!(s>>t))continue;if(t=="TITLE")continue;if(t=="LUT_3D_SIZE"){if(c.n||!(s>>c.n)||c.n<2||c.n>65)throw std::runtime_error("Invalid cube size");}else if(t=="DOMAIN_MIN"||t=="DOMAIN_MAX"){auto &a=t=="DOMAIN_MIN"?c.lo:c.hi;if(!(s>>a[0]>>a[1]>>a[2]))throw std::runtime_error("Invalid domain");}else{RGB a;std::istringstream row(line);if(!c.n||!(row>>a[0]>>a[1]>>a[2])||c.data.size()>=size_t(c.n*c.n*c.n))throw std::runtime_error("Unsupported cube row");for(auto v:a)if(!std::isfinite(v))throw std::runtime_error("Invalid cube value");c.data.push_back(a);}}if(!c.n||c.data.size()!=size_t(c.n*c.n*c.n))throw std::runtime_error("Incomplete cube");for(int k=0;k<3;++k)if(!std::isfinite(c.lo[k])||!std::isfinite(c.hi[k])||c.hi[k]<=c.lo[k])throw std::runtime_error("Invalid domain");return c;}
 RGB sample(RGB p)const{if(!n)return p;int i[3];double f[3];for(int k=0;k<3;++k){double a=std::clamp((p[k]-lo[k])/(hi[k]-lo[k]),0.,1.)*(n-1);i[k]=std::min(int(a),n-2);f[k]=a-i[k];}RGB out{};for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x){double w=(x?f[0]:1-f[0])*(y?f[1]:1-f[1])*(z?f[2]:1-f[2]);auto v=data[(i[0]+x)+n*((i[1]+y)+n*(i[2]+z))];for(int k=0;k<3;++k)out[k]+=w*v[k];}return out;}
 RGB apply(RGB p,double strength)const{if(!n||strength==0)return p;auto out=sample(p);for(int k=0;k<3;++k)out[k]=std::clamp(p[k]+strength*(out[k]-p[k]),0.,1.);return out;}
};
struct Grain {int amount=0,size=25,rough=50;bool colored=false;
 static double noise(uint32_t x,uint32_t y,uint32_t c){uint32_t h=x*374761393u+y*668265263u+c*2246822519u;h=(h^(h>>13))*1274126177u;return (h^(h>>16))/4294967295.0-.5;}
 double delta(uint32_t x,uint32_t y,int k)const{double scale=1+size/18.;double xx=x/scale,yy=y/scale;uint32_t ix=uint32_t(xx),iy=uint32_t(yy);double fx=xx-ix,fy=yy-iy;unsigned c=colored?k+1:0;double a=noise(ix,iy,c)*(1-fx)+noise(ix+1,iy,c)*fx,b=noise(ix,iy+1,c)*(1-fx)+noise(ix+1,iy+1,c)*fx;double smooth=a*(1-fy)+b*fy;return (smooth*(1-rough/100.)+noise(x,y,c)*rough/100.)*amount/100.*.35;}
 RGB apply(RGB p,int x,int y)const{if(!amount)return p;for(int k=0;k<3;++k)p[k]=std::clamp(p[k]+delta(x,y,k),0.,1.);return p;}
};
