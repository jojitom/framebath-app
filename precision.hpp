#pragma once
#include "tone.hpp"
#include <array>
#include <vector>
// Floating-point lookup values avoid intermediate 8-bit rounding.
struct ToneTable {
 static constexpr int N=4096;
 std::array<std::array<float,N+1>,3> table{};
 explicit ToneTable(const Tone& t){for(int c=0;c<3;++c)for(int i=0;i<=N;++i)table[c][i]=float(t.map(double(i)/N,c+1));}
 double map(double x,int c)const{double u=std::clamp(x,0.,1.)*N;int i=std::min(int(u),N-1);return table[c][i]+(u-i)*(table[c][i+1]-table[c][i]);}
};
