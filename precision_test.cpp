#include "precision.hpp"
#include <cassert>
int main(){Tone t;ToneTable a(t);for(int c=0;c<3;++c)for(int i=0;i<=65535;++i){double x=i/65535.;assert(std::abs(a.map(x,c)-x)<1e-6);}t.contrast=30;t.mid=125;ToneTable b(t);for(int i=0;i<=10000;++i){double x=i/10000.;assert(std::abs(b.map(x,0)-t.map(x,1))<.001);}assert(a.map(0,0)==0&&a.map(1,0)==1);}
