#include "parallel_rows.hpp"
#include <cassert>
#include <stdexcept>
int main(){
 assert(previewThreadCount(10,10,8)==1);
 assert(previewThreadCount(1000,513,4)==4);
 std::vector<int> rows(513);
 parallelRows(1000,int(rows.size()),[&](int a,int b){for(int i=a;i<b;++i)++rows[i];},4);
 for(auto n:rows)assert(n==1);
 bool failed=false;
 try{parallelRows(1000,513,[](int a,int){if(a>0)throw std::runtime_error("worker error");},4);}
 catch(const std::runtime_error&){failed=true;}
 assert(failed);
}
