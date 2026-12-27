#include "creative.hpp"
#include <cassert>
int main(){std::istringstream s("LUT_3D_SIZE 2\n0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n");auto c=Cube::read(s);RGB p{.2,.4,.7};auto q=c.apply(p,1);for(int k=0;k<3;++k)assert(std::abs(q[k]-p[k])<1e-9);Grain g;assert(g.apply(p,5,8)==p);g.amount=70;auto a=g.apply(p,5,8);assert(a==g.apply(p,5,8));assert(std::abs((a[0]-p[0])-(a[1]-p[1]))<1e-9);bool bad=false;try{std::istringstream b("LUT_3D_SIZE 2\n0 0 0\n");Cube::read(b);}catch(...){bad=true;}assert(bad);}
