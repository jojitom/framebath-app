#pragma once
#include "preview.hpp"
#include <QLibrary>
#include <QString>
#include <vector>
#ifdef FRAMEBATH_OPENCL
#define CL_TARGET_OPENCL_VERSION 120
#include <CL/cl.h>

inline constexpr const char* framebathKernel=R"CLC(
#define N 4096
float luma(float3 p){return dot(p,(float3)(.2126f,.7152f,.0722f));}
float3 hue(float h){h-=floor(h);return clamp((float3)(fabs(h*6.f-3.f)-1.f,2.f-fabs(h*6.f-2.f),2.f-fabs(h*6.f-4.f)),0.f,1.f);}
float lookup(__global const float* t,float x,int c){float u=clamp(x,0.f,1.f)*N;int i=min((int)u,N-1);int k=c*(N+1)+i;return mix(t[k],t[k+1],u-i);}
float noise(uint x,uint y,uint c){uint h=x*374761393u+y*668265263u+c*2246822519u;h=(h^(h>>13))*1274126177u;return convert_float(h^(h>>16))/4294967295.f-.5f;}
float grain(uint x,uint y,uint c,__global const float* a){
 float scale=1.f+a[46]/18.f,xx=x/scale,yy=y/scale;uint ix=(uint)xx,iy=(uint)yy;float fx=xx-ix,fy=yy-iy;
 float n=mix(mix(noise(ix,iy,c),noise(ix+1,iy,c),fx),mix(noise(ix,iy+1,c),noise(ix+1,iy+1,c),fx),fy);
 return mix(n,noise(x,y,c),a[47]/100.f)*a[45]/100.f*.35f;
}
float3 cubeSample(float3 p,int n,__global const float4* cube,__global const float* a){
 float3 lo=vload3(0,a+39),hi=vload3(0,a+42);
 float3 u=clamp((p-lo)/(hi-lo),0.f,1.f)*(n-1);
 int3 i=min(convert_int3_rtz(u),(int3)(n-2));float3 f=u-convert_float3(i);float3 result=(float3)(0.f);
 for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x){
  float w=(x?f.x:1.f-f.x)*(y?f.y:1.f-f.y)*(z?f.z:1.f-f.z);
  result+=w*cube[i.x+x+n*(i.y+y+n*(i.z+z))].xyz;
 }return result;
}
__kernel void edit(__global const ushort4* src,__global ushort4* dst,__global const float* t,__global const float* a,__global const float4* cube,uint width,uint count){
 uint id=get_global_id(0);if(id>=count)return;float3 p=convert_float4(src[id]).xyz/65535.f;
 if(a[0]!=0.f){float y=luma(p);p=(y+(p-y)*a[2])*a[1];}
 if(a[3]==0.f)p=(float3)(lookup(t,p.x,0),lookup(t,p.y,1),lookup(t,p.z,2));
 else if(a[0]!=0.f)p=clamp(p,0.f,1.f);
 if(a[4]==0.f){
  p=clamp(p*vload3(0,a+5),0.f,1.f);float hi=max(p.x,max(p.y,p.z)),lo=min(p.x,min(p.y,p.z)),d=hi-lo,l=(hi+lo)/2.f,h=0.f,s=0.f;
  if(d>1e-9f){
   s=d/max(1e-12f,1.f-fabs(2.f*l-1.f));
   if(hi==p.x)h=(p.y-p.z)/d;else if(hi==p.y)h=2.f+(p.z-p.x)/d;else h=4.f+(p.x-p.y)/d;
   h/=6.f;h-=floor(h);float pos=h*6.f;int i=(int)pos%6,j=(i+1)%6;float f=pos-floor(pos);
   float3 adj=mix(vload3(0,a+13+3*i),vload3(0,a+13+3*j),f);
   h+=adj.x/360.f;s=clamp(s*(1.f+adj.y/100.f)+a[8]/100.f*s*(1.f-s),0.f,1.f);l=clamp(l+adj.z/200.f,0.f,1.f);
   p=l+(1.f-fabs(2.f*l-1.f))*s*(hue(h)-.5f);
  }
  if(a[9]!=0.f){
   float y=dot(p,vload3(0,a+10));
   if(a[55]!=0.f){float3 q=clamp(p,0.f,1.f);float hi=max(q.x,max(q.y,q.z)),lo=min(q.x,min(q.y,q.z)),d=hi-lo;
    if(d>1e-9f){float h=hi==q.x?(q.y-q.z)/d:hi==q.y?2.f+(q.z-q.x)/d:4.f+(q.x-q.y)/d;
     h/=6.f;h-=floor(h);float pos=h*6.f;int i=(int)pos%6,j=(i+1)%6;float f=pos-floor(pos);
     y+=d*mix(a[49+i],a[49+j],f)/200.f;
    }
   }
   p=(float3)(y);
  }
  float y=clamp(luma(p),0.f,1.f);float w[3]={max(0.f,1.f-2.f*y),1.f-fabs(2.f*y-1.f),max(0.f,2.f*y-1.f)};
  for(int n=0;n<3;++n){float3 c=hue(a[31+2*n]/360.f);p+=w[n]*a[32+2*n]/400.f*(c-luma(c));}
  p=clamp(p,0.f,1.f);
 }
 if(a[37]>0.f)p=clamp(p+a[38]*(cubeSample(p,(int)a[37],cube,a)-p),0.f,1.f);
 if(a[45]!=0.f)for(int k=0;k<3;++k)p[k]=clamp(p[k]+grain(id%width,id/width,a[48]!=0.f?k+1:0,a),0.f,1.f);
 dst[id]=convert_ushort4_sat_rte((float4)(p*65535.f,65535.f));
}
)CLC";

class GpuPreview {
 QLibrary lib{"OpenCL",1};
#define CLFN(name) decltype(&name) f_##name=nullptr
 CLFN(clGetPlatformIDs); CLFN(clGetDeviceIDs); CLFN(clGetDeviceInfo); CLFN(clCreateContext); CLFN(clReleaseContext);
 CLFN(clCreateCommandQueue); CLFN(clReleaseCommandQueue); CLFN(clCreateProgramWithSource); CLFN(clBuildProgram); CLFN(clGetProgramBuildInfo); CLFN(clReleaseProgram);
 CLFN(clCreateKernel); CLFN(clReleaseKernel); CLFN(clCreateBuffer); CLFN(clReleaseMemObject); CLFN(clEnqueueWriteBuffer);
 CLFN(clSetKernelArg); CLFN(clEnqueueNDRangeKernel); CLFN(clEnqueueReadBuffer);
#undef CLFN
 cl_context ctx=nullptr;cl_command_queue queue=nullptr;cl_program program=nullptr;cl_kernel kernel=nullptr;
 cl_mem in=nullptr,out=nullptr,table=nullptr,params=nullptr,lut=nullptr;
 size_t capacity=0,lutCapacity=0;qint64 sourceKey=0;bool attempted=false,ready=false;
 QString deviceLabel="OpenCL unavailable",last="CPU";
 static void check(cl_int err){if(err!=CL_SUCCESS)throw std::runtime_error("OpenCL error "+std::to_string(err));}
 void release(cl_mem& buffer){if(buffer){f_clReleaseMemObject(buffer);buffer=nullptr;}}
 void clear(){
  release(in);release(out);release(table);release(params);release(lut);
  if(kernel){f_clReleaseKernel(kernel);kernel=nullptr;}if(program){f_clReleaseProgram(program);program=nullptr;}
  if(queue){f_clReleaseCommandQueue(queue);queue=nullptr;}if(ctx){f_clReleaseContext(ctx);ctx=nullptr;}
  ready=false;capacity=lutCapacity=0;sourceKey=0;
 }
 bool init(bool allowCpu){
  if(attempted)return ready;attempted=true;
  if(!lib.load())return false;
  try{
#define LOAD(name) f_##name=reinterpret_cast<decltype(f_##name)>(lib.resolve(#name));if(!f_##name)throw std::runtime_error("Missing OpenCL symbol " #name)
   LOAD(clGetPlatformIDs);LOAD(clGetDeviceIDs);LOAD(clGetDeviceInfo);LOAD(clCreateContext);LOAD(clReleaseContext);LOAD(clCreateCommandQueue);LOAD(clReleaseCommandQueue);
   LOAD(clCreateProgramWithSource);LOAD(clBuildProgram);LOAD(clGetProgramBuildInfo);LOAD(clReleaseProgram);LOAD(clCreateKernel);LOAD(clReleaseKernel);
   LOAD(clCreateBuffer);LOAD(clReleaseMemObject);LOAD(clEnqueueWriteBuffer);LOAD(clSetKernelArg);LOAD(clEnqueueNDRangeKernel);LOAD(clEnqueueReadBuffer);
#undef LOAD
   cl_uint n=0;check(f_clGetPlatformIDs(0,nullptr,&n));if(!n)return false;std::vector<cl_platform_id> platforms(n);check(f_clGetPlatformIDs(n,platforms.data(),nullptr));
   cl_device_id selected=nullptr;cl_uint best=0;
   for(auto platform:platforms){
    cl_uint count=0;if(f_clGetDeviceIDs(platform,allowCpu?CL_DEVICE_TYPE_ALL:CL_DEVICE_TYPE_GPU,0,nullptr,&count)!=CL_SUCCESS||!count)continue;
    std::vector<cl_device_id> devices(count);if(f_clGetDeviceIDs(platform,allowCpu?CL_DEVICE_TYPE_ALL:CL_DEVICE_TYPE_GPU,count,devices.data(),nullptr)!=CL_SUCCESS)continue;
    for(auto d:devices){cl_bool available=0,compiler=0;cl_uint units=0;f_clGetDeviceInfo(d,CL_DEVICE_AVAILABLE,sizeof available,&available,nullptr);f_clGetDeviceInfo(d,CL_DEVICE_COMPILER_AVAILABLE,sizeof compiler,&compiler,nullptr);f_clGetDeviceInfo(d,CL_DEVICE_MAX_COMPUTE_UNITS,sizeof units,&units,nullptr);if(available&&compiler&&(!selected||units>best)){selected=d;best=units;}}
   }
   if(!selected)return false;
   char name[256]={};f_clGetDeviceInfo(selected,CL_DEVICE_NAME,sizeof name,name,nullptr);deviceLabel=QString::fromUtf8(name);
   cl_int err=0;ctx=f_clCreateContext(nullptr,1,&selected,nullptr,nullptr,&err);check(err);
   queue=f_clCreateCommandQueue(ctx,selected,0,&err);check(err);
   const char* code=framebathKernel;program=f_clCreateProgramWithSource(ctx,1,&code,nullptr,&err);check(err);
   err=f_clBuildProgram(program,1,&selected,"-cl-std=CL1.2",nullptr,nullptr);
   if(err!=CL_SUCCESS){size_t bytes=0;f_clGetProgramBuildInfo(program,selected,CL_PROGRAM_BUILD_LOG,0,nullptr,&bytes);std::vector<char> log(bytes+1);f_clGetProgramBuildInfo(program,selected,CL_PROGRAM_BUILD_LOG,bytes,log.data(),nullptr);throw std::runtime_error(log.data());}
   kernel=f_clCreateKernel(program,"edit",&err);check(err);
   table=buffer(3*(ToneTable::N+1)*sizeof(float),CL_MEM_READ_ONLY);params=buffer(56*sizeof(float),CL_MEM_READ_ONLY);ready=true;return true;
  }catch(const std::exception& e){deviceLabel=QString::fromUtf8(e.what()).left(160);clear();return false;}
 }
 cl_mem buffer(size_t bytes,cl_mem_flags flags){cl_int err;auto b=f_clCreateBuffer(ctx,flags,bytes,nullptr,&err);check(err);return b;}
 void write(cl_mem buffer,size_t bytes,const void* p){check(f_clEnqueueWriteBuffer(queue,buffer,CL_TRUE,0,bytes,p,0,nullptr,nullptr));}
 template<class T> void arg(cl_uint i,const T& v){check(f_clSetKernelArg(kernel,i,sizeof(T),&v));}
public:
 ~GpuPreview(){clear();}
 QString backend()const{return last;}
 QImage edit(const QImage& source,const Tone& tone,const Color& color,const Cube& cube,const Grain& grain,int strength,double exposureDelta,int oldSat,int newSat,bool allowCpu=false){
  last="CPU";
  if(source.isNull()||(!allowCpu&&qint64(source.width())*source.height()<131072)){last="CPU · small preview";return {};}
  if(source.format()==QImage::Format_RGBX32FPx4){last="CPU · float preview";return {};}
  const bool neutralTone=!tone.contrast&&!tone.brightness&&!tone.highlights&&!tone.shadows&&!tone.whites&&!tone.blacks&&!tone.black&&tone.white==255&&tone.mid==100&&tone.identityCurves();
  const bool neutralColor=!color.warmth&&!color.tint&&!color.vibrance&&!color.mono&&color.hsl==decltype(color.hsl){}&&color.grade==decltype(color.grade){};
  const bool proxy=exposureDelta!=0||oldSat!=newSat;
  if(neutralTone&&neutralColor&&!proxy&&!grain.amount&&(!cube.n||!strength)){last="CPU · neutral preview";return {};}
  if(!init(allowCpu)){last="CPU · OpenCL unavailable";return {};}
  try{
   float a[56]={};a[0]=proxy;a[1]=std::exp2(exposureDelta/2.2);a[2]=double(100+newSat)/std::max(1,100+oldSat);a[3]=neutralTone;a[4]=neutralColor;
   a[5]=std::exp2(color.warmth/200.+color.tint/400.);a[6]=std::exp2(-color.tint/200.);a[7]=std::exp2(-color.warmth/200.+color.tint/400.);a[8]=color.vibrance;a[9]=color.mono;
   for(int c=0;c<3;++c)a[10+c]=color.mixer[c]/100.f;
   for(int i=0;i<6;++i)for(int c=0;c<3;++c)a[13+3*i+c]=color.hsl[i][c];
   for(int i=0;i<3;++i)for(int c=0;c<2;++c)a[31+2*i+c]=color.grade[i][c];
   a[37]=strength?cube.n:0;a[38]=strength/100.f;
   std::vector<float> lutData(4);
   if(a[37]){lutData.resize(cube.data.size()*4);for(int c=0;c<3;++c){a[39+c]=cube.lo[c];a[42+c]=cube.hi[c];if(!std::isfinite(a[39+c])||!std::isfinite(a[42+c])||a[42+c]-a[39+c]<1e-7f){last="CPU · LUT domain";return {};}}
    for(size_t i=0;i<cube.data.size();++i)for(int c=0;c<3;++c){if(std::abs(cube.data[i][c])>1e6){last="CPU · LUT range";return {};}lutData[4*i+c]=cube.data[i][c];}}
   a[45]=grain.amount;a[46]=grain.size;a[47]=grain.rough;a[48]=grain.colored;
   for(int i=0;i<6;++i)a[49+i]=color.bwRanges[i];a[55]=color.bwRanges!=decltype(color.bwRanges){};
   const size_t count=size_t(source.width())*source.height(),bytes=count*8;
   if(count>std::numeric_limits<cl_uint>::max())return {};
   if(capacity!=bytes){release(in);release(out);in=buffer(bytes,CL_MEM_READ_ONLY);out=buffer(bytes,CL_MEM_WRITE_ONLY);capacity=bytes;sourceKey=0;}
   if(sourceKey!=source.cacheKey()){auto input=source.convertToFormat(QImage::Format_RGBX64);if(input.isNull()||size_t(input.bytesPerLine())!=size_t(input.width())*8)throw std::runtime_error("Invalid OpenCL input");write(in,bytes,input.constBits());sourceKey=source.cacheKey();}
   size_t lutBytes=lutData.size()*sizeof(float);if(lutCapacity!=lutBytes){release(lut);lut=buffer(lutBytes,CL_MEM_READ_ONLY);lutCapacity=lutBytes;}
   write(lut,lutBytes,lutData.data());ToneTable t(tone);write(table,sizeof(t.table),t.table.data());write(params,sizeof a,a);
   cl_uint w=source.width(),n=count;arg(0,in);arg(1,out);arg(2,table);arg(3,params);arg(4,lut);arg(5,w);arg(6,n);
   size_t global=count;check(f_clEnqueueNDRangeKernel(queue,kernel,1,nullptr,&global,nullptr,0,nullptr,nullptr));
   QImage result(source.size(),QImage::Format_RGBX64);if(result.isNull())throw std::runtime_error("Cannot allocate GPU preview");
   check(f_clEnqueueReadBuffer(queue,out,CL_TRUE,0,bytes,result.bits(),0,nullptr,nullptr));result.setColorSpace(QColorSpace::SRgb);
   last="OpenCL · "+deviceLabel;return result;
  }catch(const std::exception& e){last="CPU · OpenCL error";deviceLabel=QString::fromUtf8(e.what()).left(160);clear();return {};}
 }
 QString diagnostic()const{return deviceLabel;}
};
#else
class GpuPreview {
public:
 QString backend()const{return "CPU · OpenCL not built";}
 QString diagnostic()const{return backend();}
 QImage edit(const QImage&,const Tone&,const Color&,const Cube&,const Grain&,int,double,int,int,bool=false){return {};}
};
#endif
