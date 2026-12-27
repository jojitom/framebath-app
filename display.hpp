#pragma once
#include <QColorSpace>
#include <QImage>
#include <QFile>
#include <stdexcept>
// Qt color transforms preserve the tagged source and transform a display copy.
inline QColorSpace readRgbIcc(const QString& path){QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>16*1024*1024)throw std::runtime_error("Cannot read ICC profile");auto s=QColorSpace::fromIccProfile(f.readAll());if(!s.isValid())throw std::runtime_error("Unsupported ICC profile");return s;}
inline QImage displayConvert(const QImage& source,const QColorSpace& destination){if(source.isNull())return source;QImage im=source;if(!im.colorSpace().isValid())im.setColorSpace(QColorSpace::SRgb);return im.convertedToColorSpace(destination);}
