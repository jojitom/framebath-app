#include "film_presets.hpp"
#include "catalog_workflow.hpp"
#include "preview.hpp"
#include <QCoreApplication>
#include <cassert>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 using filmPreset::HP5;
 auto standard=filmPreset::hp5(HP5::Standard);
 auto minus=filmPreset::hp5(HP5::Minus);
 auto plus=filmPreset::hp5(HP5::Plus);
 const std::array<int,6> target{3,-3,-20,-10,30,35};
 auto a=decodeExportEdits(minus,false),b=decodeExportEdits(standard,false),c=decodeExportEdits(plus,false);
 assert(a.grain.amount==10&&b.grain.amount==12&&c.grain.amount==14);
 for(const auto& v:{a,b,c})assert(v.grain.size==0&&v.grain.rough==20&&!v.grain.colored);
 assert(a.tone.endpoint(0,false)<b.tone.endpoint(0,false)&&b.tone.endpoint(0,false)<c.tone.endpoint(0,false));
 assert(std::abs(b.tone.endpoint(0,false)-10./255)<1e-10);
 assert(std::abs(c.tone.endpoint(0,false)-34./255)<1e-10);
 assert(c.tone.endpoint(0,true)<b.tone.endpoint(0,true));
 for(auto v:{a,b,c}){
  assert(v.color.mono&&v.color.bwRanges==target&&!v.cube.n);
  assert(Tone::valid(v.tone.custom[0]));
  double prev=-1;for(int i=0;i<=4096;++i){double value=v.tone.map(i/4096.,1);assert(value>=prev-1e-10&&value>=0&&value<=1);prev=value;}
  assert(encodeColor(v.color)==standard.value("color").toString());
  auto gray=v.color.apply({.4,.4,.4});for(auto p:gray)assert(std::abs(p-.4)<1e-10);
 }
 auto color=b.color;Color legacy=color;legacy.bwRanges={};
 assert(QJsonDocument::fromJson(encodeColor(legacy).toUtf8()).array().size()==31);
 assert(QJsonDocument::fromJson(encodeColor(color).toUtf8()).array().size()==37);
 assert(decodeColor(encodeColor(legacy)).bwRanges==legacy.bwRanges);
 assert(color.monochromeValue({0,0,1})>legacy.monochromeValue({0,0,1}));
 assert(color.monochromeValue({0,1,0})<legacy.monochromeValue({0,1,0}));
 assert(color.monochromeValue({1,0,1})>legacy.monochromeValue({1,0,1}));
 // Synthetic render and full-resolution export use the same preset data and preserve grayscale.
 QImage src(8,8,QImage::Format_RGBX64);
 FloatImage f;f.width=8;f.height=8;f.sourceBits=32;auto p=icc::make(icc::Space::SRGB);f.icc=icc::bytes(p.get());
 for(int y=0;y<8;++y){auto row=reinterpret_cast<QRgba64*>(src.scanLine(y));for(int x=0;x<8;++x){
  int r=x*8000,g=y*8000,blue=(x+y)*4000;row[x]=QRgba64::fromRgba64(r,g,blue,65535);
  for(auto q:{r,g,blue})f.rgb.push_back(q/65535.f);
 }}
 for(auto v:{a,b,c}){
  auto out=editPreview(src,v.tone,v.color,v.cube,v.grain,v.lutStrength,false,0,0,0,1);
  auto full=f;prepareExport(full,v,ExportOptions{});
  auto fp=v;fp.highPrecision=true;auto wide=f;prepareExport(wide,fp,ExportOptions{});
  for(uint32_t y=0;y<8;++y){auto row=reinterpret_cast<const QRgba64*>(out.constScanLine(y));for(uint32_t x=0;x<8;++x){
   assert(row[x].red()==row[x].green()&&row[x].red()==row[x].blue());
   auto i=(y*8+x)*3;
   assert(std::abs(int(export16(full.rgb[i]))-int(row[x].red()))<=3);
   assert(std::abs(full.rgb[i]-full.rgb[i+1])<1e-5&&std::abs(full.rgb[i]-full.rgb[i+2])<1e-5);
   assert(std::isfinite(wide.rgb[i])&&std::abs(wide.rgb[i]-wide.rgb[i+1])<.01&&std::abs(wide.rgb[i]-wide.rgb[i+2])<.01);
  }}
 }
 // Presets are non-destructive catalog transactions, with undo, redo and selective groups.
 auto db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(":memory:");assert(db.open());
 workflow::sql(db,"CREATE TABLE photos(path TEXT PRIMARY KEY, exposure INTEGER DEFAULT 0,saturation INTEGER DEFAULT 0,tone TEXT DEFAULT '',color TEXT DEFAULT '',creative TEXT DEFAULT '',geometry TEXT DEFAULT '')");
 workflow::sql(db,"INSERT INTO photos(path,exposure,saturation,geometry) VALUES('a',100,20,'crop'),('b',-50,-10,'rotate')");workflow::init(db);
 auto before=workflow::read(db,"a");
 {workflow::Transaction tx(db);assert(workflow::record(db,"a",standard,"HP5"));assert(workflow::record(db,"b",standard,"HP5"));tx.commit();}
 auto after=workflow::read(db,"a");assert(after.value("exposure")==before.value("exposure")&&after.value("saturation")==before.value("saturation")&&after.value("geometry")==before.value("geometry"));
 assert(decodeExportEdits(after,false).color.bwRanges==target);
 assert(workflow::step(db,"a",false)&&workflow::read(db,"a")==before);assert(workflow::step(db,"a",true)&&workflow::read(db,"a")==after);
 assert(workflow::read(db,"b").value("color")==standard.value("color"));
}
