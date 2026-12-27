#include "tone.hpp"
#include <cassert>
int main(){Tone t;for(int c=1;c<4;++c)for(int i=0;i<256;++i)assert(std::abs(t.map(i/255.,c)-i/255.)<1e-10);t.black=32;t.white=220;assert(t.map(0,1)==0);assert(t.map(1,1)==1);t.curves[1][2]=200;assert(t.map(.5,1)>t.map(.5,2));t=Tone{};t.contrast=60;assert(t.map(.25,1)<.25);assert(t.map(.75,1)>.75);}
