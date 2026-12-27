#include "export_image.hpp"
#include <QTemporaryDir>
#include <QCoreApplication>
#include <cassert>
#include <cstring>

int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 QTemporaryDir dir;assert(dir.isValid());
 auto profile=icc::make(icc::Space::SRGB);
 FloatImage image;image.width=32;image.height=16;image.sourceBits=32;image.icc=icc::bytes(profile.get());
 image.rgb.resize(size_t(image.width)*image.height*3);
 for(size_t i=0;i<image.rgb.size();i+=3){image.rgb[i]=10000.f/65535;image.rgb[i+1]=10001.f/65535;image.rgb[i+2]=.6f;}
 ExportOptions options;options.format=ExportFormat::TIFF16;
 const auto tif=dir.filePath("export.tif");
 writeExport(tif,image,options);
 auto read=FloatImage::read(QFile::encodeName(tif).toStdString());
 assert(read.width==32&&read.height==16&&read.sourceBits==16);
 assert(read.icc==image.icc);
 assert(export16(read.rgb[0])==10000&&export16(read.rgb[1])==10001);
 bool refused=false;try{writeExport(tif,image,options);}catch(const std::runtime_error&){refused=true;}assert(refused);
 auto reread=FloatImage::read(QFile::encodeName(tif).toStdString());assert(reread.rgb==read.rgb);
 options.format=ExportFormat::JPEG;options.quality=95;
 auto jpg=dir.filePath("export.jpg");writeExport(jpg,image,options);
 QImage decoded(jpg);assert(!decoded.isNull());assert(decoded.size()==QSize(32,16));assert(decoded.colorSpace().isValid());
 assert(std::abs(decoded.pixelColor(10,10).redF()-image.rgb[0])<.03);
 ExportEdits edits;edits.tone.brightness=50;edits.color.warmth=20;edits.grain.amount=10;
 options.maxWidth=16;options.maxHeight=16;
 auto reduced=image;prepareExport(reduced,edits,options);assert(reduced.width==16&&reduced.height==8);
 assert(reduced.rgb[0]>image.rgb[0]);assert(!reduced.icc.empty());
 options.maxWidth=100;options.maxHeight=100;assert(exportSize(32,16,options)==QSize(32,16));
 options.maxWidth=10;options.maxHeight=3;assert(exportSize(32,16,options)==QSize(6,3));
 FloatImage pattern;pattern.width=2;pattern.height=2;pattern.rgb={0,0,0,1,1,1,1,1,1,0,0,0};resizeExport(pattern,QSize(1,1));assert(pattern.rgb[0]==.5f);
 edits.highPrecision=true;edits.grain.amount=0;edits.tone=Tone{};edits.color=Color{};
 options.maxWidth=0;options.maxHeight=0;auto hp=image;prepareExport(hp,edits,options);assert(hp.width==32&&hp.height==16);
 assert(std::abs(hp.rgb[0]-image.rgb[0])<.005f);
 assert(export16(-1)==0&&export16(2)==65535);

 options.space=ExportSpace::AdobeRGB;edits.highPrecision=false;
 auto adobe=image;prepareExport(adobe,edits,options);assert(adobe.icc!=image.icc);
 auto ap=icc::read(adobe.icc);icc::rgb(ap.get());
 auto roundtrip=adobe.rgb;icc::convert(roundtrip,ap.get(),profile.get());
 for(size_t n=0;n<roundtrip.size();++n)assert(std::abs(roundtrip[n]-image.rgb[n])<.005f);
 options.format=ExportFormat::TIFF16;auto adobeTif=dir.filePath("adobe.tif");writeExport(adobeTif,adobe,options);
 auto tagged=FloatImage::read(QFile::encodeName(adobeTif).toStdString());assert(tagged.icc==adobe.icc);
 options.format=ExportFormat::JPEG;auto adobeJpg=dir.filePath("adobe.jpg");writeExport(adobeJpg,adobe,options);
 QImage adobeDecoded(adobeJpg);assert(!adobeDecoded.isNull()&&adobeDecoded.colorSpace().isValid());
 assert(adobeDecoded.colorSpace()!=decoded.colorSpace());

 for(auto space:{ExportSpace::P3,ExportSpace::ProPhoto}){
  options.space=space;options.ppi=240;auto wide=image;prepareExport(wide,edits,options);assert(wide.icc!=image.icc);auto wp=icc::read(wide.icc);auto back=wide.rgb;icc::convert(back,wp.get(),profile.get());
  for(size_t i=0;i<back.size();++i)assert(std::abs(back[i]-image.rgb[i])<.006f);
  options.format=ExportFormat::TIFF16;auto name=dir.filePath(space==ExportSpace::P3?"p3.tif":"prophoto.tif");writeExport(name,wide,options);auto tagged=FloatImage::read(QFile::encodeName(name).toStdString());assert(tagged.icc==wide.icc);
  std::unique_ptr<TIFF,decltype(&TIFFClose)> tf(TIFFOpen(QFile::encodeName(name).constData(),"r"),TIFFClose);float dpi=0;assert(TIFFGetField(tf.get(),TIFFTAG_XRESOLUTION,&dpi)&&dpi==240);
  options.format=ExportFormat::JPEG;auto jpgName=dir.filePath(space==ExportSpace::P3?"p3.jpg":"prophoto.jpg");writeExport(jpgName,wide,options);QImage jpgImage(jpgName);assert(!jpgImage.isNull()&&jpgImage.colorSpace().isValid());assert(std::abs(jpgImage.dotsPerMeterX()*.0254-240)<2);
 }
 edits.geometry.turns=1;edits.geometry.crop=QRectF(.25,.25,.5,.5);
 auto cropped=image;prepareExport(cropped,edits,options);assert(cropped.width==8&&cropped.height==16);
 auto cropFile=dir.filePath("crop.tif");options.format=ExportFormat::TIFF16;writeExport(cropFile,cropped,options);
 auto cropRead=FloatImage::read(QFile::encodeName(cropFile).toStdString());assert(cropRead.width==8&&cropRead.height==16&&cropRead.sourceBits==16);
}
