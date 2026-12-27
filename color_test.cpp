#include "color.hpp"
#include <cassert>
int main(){Color c;RGB p{.2,.4,.7};assert(c.apply(p)==p);c.mono=1;auto q=c.apply(p);assert(q[0]==q[1]&&q[1]==q[2]);c=Color{};c.warmth=50;q=c.apply(p);assert(q[0]>p[0]&&q[2]<p[2]);c=Color{};c.hsl[0][1]=-100;q=c.apply({1,0,0});assert(std::abs(q[0]-q[1])<1e-8);c.grade[1]={120,100};q=c.apply({.5,.5,.5});assert(q[1]>q[0]);}
