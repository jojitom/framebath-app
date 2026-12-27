#pragma once
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <initializer_list>

// Prefer existing catalogs over preset-only directories across all names.
// Never move or overwrite data just because the executable was renamed.
inline QString chooseFramebathDataRoot(const QString& current,const QString& previous,const QString& legacy){
 for(const auto& root:{current,previous,legacy})
  if(QFileInfo::exists(root+"/catalog.sqlite"))return root;
 for(const auto& root:{current,previous,legacy})
  if(QDir(root+"/presets").exists())return root;
 return current;
}
inline QString framebathDataRoot(){
 const auto base=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
 return chooseFramebathDataRoot(base+"/framebath",base+"/halide",base+"/photo-editor");
}
inline const char* framebathEnvKey(const char* current,const char* previous,const char* legacy=nullptr){
 if(qEnvironmentVariableIsSet(current))return current;
 if(qEnvironmentVariableIsSet(previous))return previous;
 if(legacy&&qEnvironmentVariableIsSet(legacy))return legacy;
 return current;
}
inline bool framebathFlag(const char* current,const char* previous,const char* legacy){
 return qEnvironmentVariableIsSet(framebathEnvKey(current,previous,legacy));
}
inline int framebathInt(const char* current,const char* previous,const char* legacy){
 return qEnvironmentVariableIntValue(framebathEnvKey(current,previous,legacy));
}
