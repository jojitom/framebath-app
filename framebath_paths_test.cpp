#include "framebath_paths.hpp"
#include <QTemporaryDir>
#include <QFile>
#include <cassert>
int main(){
 QTemporaryDir dir;assert(dir.isValid());
 auto current=dir.filePath("framebath"),previous=dir.filePath("halide"),legacy=dir.filePath("photo-editor");
 auto root=[&]{return chooseFramebathDataRoot(current,previous,legacy);};
 auto presets=[](const QString& path){assert(QDir().mkpath(path+"/presets"));};
 auto catalog=[](const QString& path){QFile file(path+"/catalog.sqlite");assert(file.open(QIODevice::WriteOnly));};
 assert(root()==current);
 presets(legacy);assert(root()==legacy);
 presets(previous);assert(root()==previous);
 presets(current);assert(root()==current);
 catalog(legacy);assert(root()==legacy);
 catalog(previous);assert(root()==previous);
 catalog(current);assert(root()==current);
 const char* now="FRAMEBATH_TEST_THREADS",*before="HALIDE_TEST_THREADS",*old="PHOTO_TEST_THREADS";
 qunsetenv(now);qunsetenv(before);qunsetenv(old);
 assert(!framebathFlag(now,before,old));
 qputenv(old,"4");assert(framebathFlag(now,before,old));assert(framebathInt(now,before,old)==4);
 qputenv(before,"8");assert(framebathInt(now,before,old)==8);
 qputenv(now,"12");assert(framebathInt(now,before,old)==12);
 qunsetenv("FRAMEBATH_GPU");qputenv("HALIDE_GPU","0");
 assert(qEnvironmentVariable(framebathEnvKey("FRAMEBATH_GPU","HALIDE_GPU"))=="0");
 qputenv("FRAMEBATH_GPU","1");
 assert(qEnvironmentVariable(framebathEnvKey("FRAMEBATH_GPU","HALIDE_GPU"))=="1");
}
