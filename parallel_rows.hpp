#pragma once
#include <algorithm>
#include <cstdint>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

// The caller owns a detached pixel buffer. Each task writes an exclusive set of rows.
// Small jobs avoid thread startup costs; also leave CPU capacity for ART and the UI.
inline unsigned previewThreadCount(int width,int height,unsigned limit=0){
 if(width<=0||height<=0)return 1;
 const unsigned available=std::max(1u,std::thread::hardware_concurrency());
 const unsigned automatic=std::clamp(available/2,1u,8u);
 const unsigned cap=limit?std::clamp(limit,1u,16u):automatic;
 const auto pixels=uint64_t(width)*uint64_t(height);
 return std::min({cap,unsigned(height),unsigned(std::clamp<uint64_t>(pixels/65536,1,16))});
}
template<class F> void parallelRows(int width,int height,F&& task,unsigned limit=0){
 if(width<=0||height<=0)return;
 const auto count=previewThreadCount(width,height,limit);
 if(count==1){task(0,height);return;}
 std::exception_ptr failure;
 std::mutex mutex;
 auto run=[&](int first,int last){
  try{task(first,last);}catch(...){std::lock_guard lock(mutex);if(!failure)failure=std::current_exception();}
 };
 {
  std::vector<std::jthread> workers;
  workers.reserve(count-1);
  for(unsigned i=1;i<count;++i)workers.emplace_back(run,int(int64_t(height)*i/count),int(int64_t(height)*(i+1)/count));
  run(0,height/int(count));
 }
 if(failure)std::rethrow_exception(failure);
}
