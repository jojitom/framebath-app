#include "floatimage.hpp"
#include "icc.hpp"
#include <QtWidgets>
#include <QtSql>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QProcess>
#include <QThread>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QImageReader>
#include <QShortcut>
#include <atomic>
#include <memory>
#include "tonewidgets.hpp"
#include "color.hpp"
#include "waveform.hpp"
#include "creative.hpp"
#include "precision.hpp"
#include "display.hpp"
#include "preview.hpp"
#include "display_frame.hpp"
#include "render_cache.hpp"
#include "export_image.hpp"
#include "framebath_paths.hpp"
#include "gpu_preview.hpp"
#include "catalog_workflow.hpp"
#include "edit_codec.hpp"
#include "colorwidgets.hpp"
#include "canvas.hpp"
#include "controls.hpp"
#include "theme.hpp"
#include "film_presets.hpp"
#include <QElapsedTimer>
#include <QSaveFile>
#include <QInputDialog>
#include <stdexcept>

struct Engine {
 QTemporaryDir tmp{QDir::tempPath()+"/framebath-XXXXXX"};
 QString exe=qEnvironmentVariable("ART_CLI", "ART-cli");
 QString socket=tmp.filePath("engine.sock");
 QProcess server;
 QString opened,openedStamp;
 int edge=0,fullWidth=0,fullHeight=0;
 Engine(){ if(!tmp.isValid()) throw std::runtime_error("Cannot create private workspace"); }
 QJsonValue cmd(QStringList args,int timeout=120000){
  QProcess p; p.start(exe, QStringList{"--socket",socket,"--cmd"}+args);
  if(!p.waitForStarted(3000)||!p.waitForFinished(timeout)){p.kill();p.waitForFinished();throw std::runtime_error("ART command unavailable or timed out");}
  auto obj=QJsonDocument::fromJson(p.readAllStandardOutput()).object();
  if(p.exitCode()!=0||!obj.value("ok").toBool()) throw std::runtime_error((obj.value("error").toString()+" "+QString::fromUtf8(p.readAllStandardError())).toStdString());
  return obj.value("result");
 }
 void start(){server.setStandardOutputFile(QProcess::nullDevice());server.setStandardErrorFile(QProcess::nullDevice());server.start(exe,{"--socket",socket,"--server"});if(!server.waitForStarted(5000))throw std::runtime_error("ART-cli not found. Set ART_CLI to its executable."); for(int i=0;i<50;++i){if(server.state()==QProcess::NotRunning)break; if(QFileInfo::exists(socket)){cmd({"ping"});return;}QThread::msleep(100);}throw std::runtime_error("ART server did not start");}
 ~Engine(){if(server.state()!=QProcess::NotRunning){server.terminate();if(!server.waitForFinished(2000)){server.kill();server.waitForFinished();}}}
 void prepare(QString path,double exposure,int saturation){
  const auto stamp=sourceStamp(path);
  if(stamp.isEmpty())throw std::runtime_error("Source photograph is missing");
  if(opened!=path||openedStamp!=stamp){opened.clear();cmd({"open",path});cmd({"apply",":neutral"});auto info=cmd({"get-info"}).toObject();fullWidth=info.value("full_width").toInt();fullHeight=info.value("full_height").toInt();edge=qMax(fullWidth,fullHeight);opened=path;openedStamp=stamp;}
  QFile f(tmp.filePath("adjust.arp"));if(!f.open(QIODevice::WriteOnly|QIODevice::Truncate))throw std::runtime_error("Cannot write profile");
  f.write(QString("[Exposure]\nCompensation=%1\n[Saturation]\nEnabled=true\nSaturation=%2\n").arg(exposure,0,'f',2).arg(saturation).toUtf8());f.close();
  cmd({"apply","--merge","live-adjustments",f.fileName()});
 }
 FloatImage exportFull(const QString& path,double exposure,int saturation){
  prepare(path,exposure,saturation);
  if(fullWidth<=0||fullHeight<=0||qint64(fullWidth)*fullHeight>60000000)throw std::runtime_error("Export supports known dimensions up to 60 megapixels");
  const auto out=tmp.filePath("export-source.tif");QFile::remove(out);
  const auto info=cmd({"export",out,"--format","tif","--bits","32"},15*60*1000).toObject();
  auto a=FloatImage::read(QFile::encodeName(out).toStdString());
  if(a.sourceBits!=32||a.width!=uint32_t(info.value("width").toInt())||a.height!=uint32_t(info.value("height").toInt())||a.width!=uint32_t(fullWidth)||a.height!=uint32_t(fullHeight)||uint64_t(a.width)*a.height>60000000)
   throw std::runtime_error("ART did not return the expected full-size 32-bit TIFF");
  return a;
 }
 QImage render(QString path,double exposure,int saturation,bool detail=false){
  prepare(path,exposure,saturation);
  if(detail&&(fullWidth<=0||fullHeight<=0||qint64(fullWidth)*fullHeight>60000000))throw std::runtime_error("Full detail requires known dimensions up to 60 megapixels");
  double scale=detail?1.0:(edge>0?qMin(1.0,1800.0/edge):0.25);
  if(framebathFlag("FRAMEBATH_HIGH_PRECISION","HALIDE_HIGH_PRECISION","PHOTO_HIGH_PRECISION")){
   QString out=tmp.filePath("precision.tif");QFile::remove(out);cmd({"export",out,"--format","tif","--bits","32","--fast",QString::number(detail?edge:1800)});
   auto a=FloatImage::read(QFile::encodeName(out).toStdString());auto source=icc::read(a.icc);auto working=icc::make(icc::Space::ProPhoto);icc::convert(a.rgb,source.get(),working.get());a.icc=icc::bytes(working.get());auto cs=QColorSpace::fromIccProfile(QByteArray(reinterpret_cast<const char*>(a.icc.data()),qsizetype(a.icc.size())));if(!cs.isValid())throw std::runtime_error("High precision TIFF has no supported ICC profile");
   QImage im(int(a.width),int(a.height),QImage::Format_RGBX32FPx4);if(im.isNull())throw std::runtime_error("Cannot allocate float preview");im.setColorSpace(cs);for(uint32_t y=0;y<a.height;++y){auto row=reinterpret_cast<float*>(im.scanLine(y));for(uint32_t x=0;x<a.width;++x){auto i=(size_t(y)*a.width+x)*3;for(int c=0;c<3;++c)row[4*x+c]=a.rgb[i+c];row[4*x+3]=1.f;}}return im;
  }
  QString out=tmp.filePath("preview.png");QFile::remove(out);cmd({"preview",out,"--scale",QString::number(scale)});QImage im(out);if(im.isNull())throw std::runtime_error("Invalid preview");return im;
 }
 QImage thumbnail(const QString &path){QString out=tmp.filePath("thumb.png");QFile::remove(out);cmd({"thumbnail",path,out,"256","--no-profile"});QImage im(out);if(im.isNull())throw std::runtime_error("Invalid thumbnail");return im;}
};
struct Result {QImage image, baseline; QString error;};
class Window:public QMainWindow{
 friend int uiSmoke();
 enum Tool{Adjust,ColorTool,Film,CropTool,Proof,History};
 // Catalog and rendering state.
 QSqlDatabase db;QString cacheDir,active;QJsonObject copiedEdits;QSet<QString> failedThumbs;
 Tone tone;Color color;Grain grain;Cube cube;QString lutText;int lutStrength=100;Geometry geometry;
 QImage image,rawPreview,baseline,lastScope;QString baselineKey,rawKey;RenderCache renderCache;DraftPreviewCache draftCache;
 QColorSpace monitorSpace{QColorSpace::SRgb};std::vector<unsigned char> proofProfile;bool proofEnabled=false,gamutEnabled=false;int proofIntent=INTENT_RELATIVE_COLORIMETRIC;
 int dirty=0,renderedEv=0,renderedSat=0;quint64 revision=0,sourceGeneration=0,displaySettingsGeneration=0;
 bool busy=false,closing=false,pending=false,loading=false,detailMode=false,exporting=false,displayBusy=false,displayPending=false,editBusy=false,editPending=false,draft=false,cropMode=false,gridMode=false;
 QTimer editTimer,settleTimer,saveTimer,thumbTimer,debounce,stripTimer,lookTimer;
 QThread thread,editThread,displayThread,exportThread;QObject *worker=nullptr,*editWorker=nullptr,*displayWorker=nullptr,*exportWorker=nullptr;
 std::unique_ptr<Engine> engine;std::unique_ptr<GpuPreview> gpu;
 // Workspace.
 QSplitter *workspaceSplitter=nullptr,*verticalSplitter=nullptr;QWidget *header=nullptr,*dock=nullptr,*adjustPanel=nullptr,*filmPanel=nullptr;QStackedWidget* panels=nullptr;QButtonGroup* rail=nullptr;Canvas* canvas=nullptr;PreviewViewer* viewer=nullptr;film::List* browser=nullptr;
 QMenuBar* menus=nullptr;QAction *showTools=nullptr,*showStrip=nullptr,*toolsRight=nullptr,*gridAction=nullptr;QActionGroup* surrounds=nullptr;
 QLabel *photoName=nullptr,*zoomLabel=nullptr,*exportStatus=nullptr,*gpuStatus=nullptr,*countLabel=nullptr,*lutLabel=nullptr;StatusText* status=nullptr;
 QPushButton* exportButton=nullptr;QToolButton *fitButton=nullptr,*actualButton=nullptr,*detailButton=nullptr,*before=nullptr,*splitButton=nullptr,*clip=nullptr,*scopeButton=nullptr;
 StarRating *rating=nullptr,*filter=nullptr;QLineEdit* search=nullptr;ResetSlider* cellSize=nullptr;Segments* layoutSwitch=nullptr;
 // Tools.
 Histogram* hist=nullptr;Waveform* wave=nullptr;CurveWidget* curve=nullptr;Section* curveSection=nullptr;
 QSlider *ev=nullptr,*sat=nullptr,*straighten=nullptr;QList<QSlider*> toneSliders,colorSliders,creativeSliders;std::array<GradeWheel*,3> gradeWheels{};std::array<ColorChip*,6> chips{};
 Switch *monochrome=nullptr,*grainColor=nullptr,*gpuToggle=nullptr;QButtonGroup* ratios=nullptr;QToolButton* portrait=nullptr;QListWidget* historyList=nullptr;
 struct Look{QPointer<LookTile> tile;QJsonObject patch;QString file;};QList<Look> looks;QGridLayout* userLooks=nullptr;QLabel* noLooks=nullptr;std::atomic<quint64> lookTicket{0};
 struct QuickEdit{int key;SliderRow* row;};QList<QuickEdit> quickEdits;const QuickEdit* quick=nullptr;double quickRemainder=0;

 void notify(const QString& s){if(canvas)canvas->toast->show(s,2600);}
 void fail(const QString& s){if(status)status->setText(s);if(canvas)canvas->toast->show(s,7000);}
 void query(QString sql){QSqlQuery q(db);if(!q.exec(sql))throw std::runtime_error(q.lastError().text().toStdString());}
 QString thumbPath(const QString &path){QFileInfo f(path);return cacheDir+"/"+QString::fromLatin1(QCryptographicHash::hash((path+"|"+QString::number(f.size())+"|"+QString::number(f.lastModified().toMSecsSinceEpoch())).toUtf8(),QCryptographicHash::Sha256).toHex())+".png";}
 int currentTool()const{return panels->currentIndex();}
 bool toolVisible(int t)const{return currentTool()==t&&adjustPanel->isVisibleTo(this);}
 QListWidgetItem* itemFor(const QString& path){for(int i=0;i<browser->count();++i)if(browser->item(i)->data(film::Path).toString()==path)return browser->item(i);return nullptr;}
 void refresh(){
  if(!flushEdits())return;
  const QString previous=active;const auto chosen=browser->selectedItems().size()>1?selectedPaths():QStringList{};QSignalBlocker block(browser);browser->clear();
  QSqlQuery q(db);q.prepare("SELECT path,rating FROM photos WHERE rating>=? ORDER BY path");q.addBindValue(filter->value());if(!q.exec()){fail(q.lastError().text());return;}
  while(q.next()){
   auto p=q.value(0).toString();const QFileInfo info(p);if(!info.fileName().contains(search->text(),Qt::CaseInsensitive))continue;
   auto item=new QListWidgetItem(info.fileName(),browser);item->setData(film::Path,p);item->setData(film::Rating,q.value(1));item->setToolTip(p);
   if(!info.exists())item->setData(film::Missing,true);else{QPixmap pix(thumbPath(p));if(!pix.isNull())item->setIcon(QIcon(pix));}
   if(p==previous)browser->setCurrentItem(item);
  }
  if(!browser->currentItem()&&browser->count())browser->setCurrentRow(0);
  for(const auto& p:chosen)if(auto item=itemFor(p))item->setSelected(true);
  block.unblock();browser->relayout();
  if(browser->currentItem()){browser->scrollToItem(browser->currentItem());if(browser->currentItem()->data(film::Path).toString()!=previous)select();}
  else{
   active.clear();detailMode=false;{QSignalBlocker b(detailButton);detailButton->setChecked(false);}++revision;++sourceGeneration;editTimer.stop();settleTimer.stop();draft=false;image=QImage();rawPreview=QImage();baseline=QImage();baselineKey.clear();rawKey.clear();loadScopes({});viewer->clear();rating->setValue(0);photoName->clear();status->setText({});setWindowTitle("Framebath");
  }
  updateWorkspace();updateSelection();thumbTimer.start();
 }
 // One place decides what the canvas shows and which tools can act.
 void updateWorkspace(){
  const bool has=!active.isEmpty();
  if(!has){
   bool any=false;QSqlQuery q(db);if(q.exec("SELECT 1 FROM photos LIMIT 1"))any=q.next();
   canvas->emptyTitle->setText(any?"No photos match":"Start with a photo");
   canvas->emptyText->setText(any?"Nothing in this catalog fits the search and rating filter.":"Drop photos or a folder here. Your originals are never changed.");
   for(auto b:canvas->empty->findChildren<QPushButton*>())b->setVisible(b->property("clears").toBool()==any);
  }
  canvas->setMode(!has?Canvas::Empty:cropMode?Canvas::Crop:Canvas::Photo);
  rating->setEnabled(has);exportButton->setEnabled(has&&!exporting);panels->setEnabled(has||currentTool()==Proof);
 }
 void updateSelection(){
  const int n=int(browser->selectedItems().size()),all=browser->count();
  countLabel->setText(n>1?QString("%1 of %2 selected").arg(n).arg(all):QString(all==1?"%1 photo":"%1 photos").arg(all));
  exportButton->setText(n>1?QString("Export %1").arg(n):"Export");browser->viewport()->update();
 }
 void ensureEngine(){if(!engine||engine->server.state()==QProcess::NotRunning){engine.reset();engine=std::make_unique<Engine>();engine->start();}}
 void nextThumb(){if(busy||closing||pending||debounce.isActive())return;for(int i=0;i<browser->count();++i){auto item=browser->item(i);QString path=item->data(film::Path).toString();if(!item->icon().isNull()||failedThumbs.contains(path)||!QFileInfo::exists(path))continue;QString dest=thumbPath(path);busy=true;QMetaObject::invokeMethod(worker,[this,path,dest]{Result r;try{ensureEngine();r.image=engine->thumbnail(path);if(!r.image.save(dest,"PNG"))throw std::runtime_error("Cannot cache thumbnail");}catch(const std::exception &e){r.error=QString::fromUtf8(e.what());engine.reset();}QMetaObject::invokeMethod(this,[this,path,r]{busy=false;if(closing)return;if(!r.error.isEmpty())failedThumbs.insert(path);else for(int i=0;i<browser->count();++i){auto item=browser->item(i);if(item->data(film::Path).toString()==path){item->setIcon(QIcon(QPixmap::fromImage(r.image)));stripTimer.start();}}if(pending)render();else thumbTimer.start();},Qt::QueuedConnection);},Qt::QueuedConnection);return;}}
 void loadScopes(const QImage& im){lastScope=im;hist->load(im);curve->setBackdrop(hist->data());if(!wave->isHidden())wave->load(im);}
 void setScope(int mode){
  static const QStringList names{"Histogram","Luma waveform","RGB overlay","RGB parade","Vectorscope"};mode=qBound(0,mode,4);
  scopeButton->setText(names[mode]);hist->setVisible(mode==0);wave->setVisible(mode>0);if(mode>0){wave->setFixedHeight(mode==4?236:168);wave->setMode(mode-1);wave->load(lastScope);}
  QSettings("Framebath","Framebath").setValue("workspace/scope",mode);
 }
 void showImage(bool settingsChanged=true){
  if(settingsChanged)++displaySettingsGeneration;
  if(closing)return;
  auto input=(before&&before->isChecked()&&!baseline.isNull())?baseline:image;
  if(input.isNull())return;
  if(displayBusy){displayPending=true;return;}
  displayBusy=true;displayPending=false;
  const auto generation=sourceGeneration,settings=displaySettingsGeneration;const auto g=geometry;const auto reference=geometrySize(rawPreview.size(),g);
  const auto other=splitButton&&splitButton->isChecked()?baseline:QImage();
  DisplayOptions opts{monitorSpace,proofProfile,clip&&clip->isChecked(),proofEnabled,gamutEnabled,proofIntent};
  QMetaObject::invokeMethod(displayWorker,[this,input,other,generation,settings,reference,g,opts=std::move(opts)]{
   DisplayFrame frame,compare;QString error;QElapsedTimer timer;timer.start();
   try{frame=makeDisplayFrame(applyGeometry(input,g),opts);if(!other.isNull())compare=makeDisplayFrame(applyGeometry(other,g),opts);}catch(const std::exception& e){error=QString::fromUtf8(e.what());}
   const auto ms=timer.elapsed();
   QMetaObject::invokeMethod(this,[this,frame,compare,error,generation,settings,reference,ms]{
    displayBusy=false;if(closing)return;
    if(generation==sourceGeneration&&settings==displaySettingsGeneration){
     if(!error.isEmpty())fail(error);
     else if(!frame.pixels.isNull()){
      viewer->setFrame(frame.pixels,reference);viewer->setComparison(compare.pixels);
      loadScopes(frame.scope);
      if(framebathFlag("FRAMEBATH_PREVIEW_TIMING","HALIDE_PREVIEW_TIMING","PHOTO_PREVIEW_TIMING"))qInfo()<<"Display processing:"<<ms<<"ms";
     }
    }
    if(displayPending)showImage(false);
   },Qt::QueuedConnection);
  },Qt::QueuedConnection);
 }

 QList<int*> colorFields(){QList<int*> a{&color.warmth,&color.tint,&color.vibrance};for(auto &v:color.mixer)a<<&v;for(auto &v:color.hsl)for(auto &x:v)a<<&x;for(auto &v:color.grade)for(auto &x:v)a<<&x;for(auto &v:color.bwRanges)a<<&v;return a;}
 QString colorData(){return encodeColor(color);}
 void saveColor(){if(loading||active.isEmpty())return;markDirty(4);scheduleEdit();}
 void loadColor(QString data){color=decodeColor(data);auto fields=colorFields();monochrome->setChecked(color.mono);for(int i=0;i<fields.size();++i){colorSliders[i]->setValue(*fields[i]);*fields[i]=colorSliders[i]->value();}for(int n=0;n<3;++n)if(gradeWheels[n])gradeWheels[n]->setValues(color.grade[n][0],color.grade[n][1]);markChips();}
 void markChips(){for(int n=0;n<6;++n)if(chips[n])chips[n]->mark(color.hsl[n]!=std::array<int,3>{});}
 Section* section(QVBoxLayout* page,const QString& title){auto s=new Section(title);page->addWidget(s);return s;}
 SliderRow* colorRow(Section* to,QVBoxLayout* layout,int i,const QString& name){
  const int lo=i>=30?-100:i>=24?0:i>=6&&(i-6)%3==0?-180:-100;
  const int hi=i>=24&&i<30&&(i-24)%2==0?360:i>=6&&i<24&&(i-6)%3==0?180:100;
  auto r=to->add(new SliderRow(name,lo,hi,*colorFields()[i]),layout);colorSliders[i]=r->slider;
  connect(r->slider,&QSlider::valueChanged,this,[this,i](int v){*colorFields()[i]=v;if(i>=24&&i<30){int n=(i-24)/2;if(gradeWheels[n])gradeWheels[n]->setValues(color.grade[n][0],color.grade[n][1]);}if(i>=6&&i<24)markChips();saveColor();});
  return r;
 }
 static QGradientStops between(QColor a,QColor b,QColor c){return {{0,a},{.5,b},{1,c}};}
 void buildColor(QVBoxLayout* page){
  colorSliders=QList<QSlider*>(36,nullptr);
  auto balance=section(page,"White balance");
  colorRow(balance,balance->body,0,"Warmth")->slider->setTrack(between("#3F78C8","#555555","#D7953A"));
  colorRow(balance,balance->body,1,"Tint")->slider->setTrack(between("#4C9A58","#555555","#B75AA8"));
  colorRow(balance,balance->body,2,"Vibrance");

  const QStringList names{"Red","Yellow","Green","Cyan","Blue","Magenta"};
  auto editor=section(page,"Color editor");auto row=theme::row(0);auto group=new QButtonGroup(this);auto stack=new QStackedWidget;
  for(int n=0;n<6;++n){
   auto at=[n](int degrees,int s=135,int v=200){return QColor::fromHsv((n*60+degrees+720)%360,s,v);};
   auto chip=new ColorChip(at(0,150,212),names[n]);chips[n]=chip;group->addButton(chip,n);if(n)row->addStretch();row->addWidget(chip);
   auto rows=new QWidget;auto l=theme::column(rows,{0,8,0,0});
   colorRow(editor,l,6+n*3,"Hue")->slider->setTrack({{0,at(-180)},{.167,at(-120)},{.333,at(-60)},{.5,at(0)},{.667,at(60)},{.833,at(120)},{1,at(180)}});
   colorRow(editor,l,7+n*3,"Saturation")->slider->setTrack({{0,QColor("#6A6A6A")},{1,at(0,190,210)}});
   colorRow(editor,l,8+n*3,"Lightness")->slider->setTrack(between(at(0,200,60),at(0,185,190),at(0,50,250)));stack->addWidget(rows);
  }
  chips[0]->setChecked(true);editor->body->addLayout(row);editor->body->addWidget(stack);connect(group,&QButtonGroup::idClicked,stack,&QStackedWidget::setCurrentIndex);

  // The three wheels stay side by side, so the balance between them can be read as one picture.
  auto grading=section(page,"Color balance");auto wheels=theme::row(4);auto zoneRows=new QStackedWidget;const QStringList zones{"Shadows","Midtones","Highlights"};
  auto pick=[this,zoneRows](int n){for(int k=0;k<3;++k)gradeWheels[k]->setActive(k==n);zoneRows->setCurrentIndex(n);};
  for(int n=0;n<3;++n){
   auto cell=new QWidget;auto l=theme::column(cell,{},2);auto wheel=new GradeWheel;gradeWheels[n]=wheel;wheel->setFixedHeight(96);l->addWidget(wheel);auto name=theme::label(zones[n]);name->setAlignment(Qt::AlignCenter);l->addWidget(name);wheels->addWidget(cell,1);
   auto rows=new QWidget;auto r=theme::column(rows,{0,8,0,0});QGradientStops spectrum;for(int k=0;k<=6;++k)spectrum<<QGradientStop(k/6.,QColor::fromHsv(k*60%360,165,205));
   colorRow(grading,r,24+2*n,"Hue")->slider->setTrack(spectrum);colorRow(grading,r,25+2*n,"Strength");zoneRows->addWidget(rows);
   wheel->touched=[pick,n]{pick(n);};
   wheel->changed=[this,n](int h,int s){colorSliders[24+2*n]->setValue(h);colorSliders[25+2*n]->setValue(s);};
  }
  pick(1);grading->body->addLayout(wheels);grading->body->addWidget(zoneRows);

  auto bw=section(page,"Black & white");monochrome=new Switch;monochrome->setAccessibleName("Black & white");monochrome->setToolTip("Convert to black & white");bw->addHeader(monochrome);
  auto mix=new QWidget;auto l=theme::column(mix);bw->body->addWidget(mix);
  l->addWidget(theme::label("Channel mix"));for(int i=3;i<6;++i)colorRow(bw,l,i,QStringList{"Red","Green","Blue"}[i-3]);
  l->addSpacing(8);l->addWidget(theme::label("Brightness by color"));
  for(int n=0;n<6;++n)colorRow(bw,l,30+n,names[n])->slider->setTrack(between(QColor::fromHsv(n*60,190,70),QColor::fromHsv(n*60,165,175),QColor::fromHsv(n*60,60,245)));
  auto off=theme::label("Turn on to mix how bright each color becomes.");bw->body->addWidget(off);
  mix->setVisible(color.mono!=0);connect(monochrome,&QCheckBox::toggled,this,[this,mix,off,bw](bool on){color.mono=on;mix->setVisible(on);off->setVisible(!on);if(on&&!bw->isOpen())bw->setOpen(true);saveColor();});
  page->addStretch();
 }
 QString creativeData(){return QString::fromUtf8(QJsonDocument(QJsonObject{{"amount",grain.amount},{"size",grain.size},{"roughness",grain.rough},{"colored",grain.colored},{"lut",lutText},{"strength",lutStrength}}).toJson(QJsonDocument::Compact));}
 void saveCreative(){if(loading||active.isEmpty())return;markDirty(8);scheduleEdit();}
 void loadCreative(QString data){auto o=QJsonDocument::fromJson(data.toUtf8()).object();grain.amount=qBound(0,o.value("amount").toInt(),100);grain.size=qBound(0,o.value("size").toInt(25),100);grain.rough=qBound(0,o.value("roughness").toInt(50),100);grain.colored=o.value("colored").toBool();lutStrength=qBound(0,o.value("strength").toInt(100),100);lutText=o.value("lut").toString();cube=Cube{};if(!lutText.isEmpty()){try{std::istringstream in(lutText.toStdString());cube=Cube::read(in);}catch(...){lutText.clear();}}int vals[]={grain.amount,grain.size,grain.rough,lutStrength};for(int i=0;i<4;++i)creativeSliders[i]->setValue(vals[i]);grainColor->setChecked(grain.colored);showLut();}
 QString presetDir(){QString d=framebathDataRoot()+"/presets";QDir().mkpath(d);return d;}
 void savePreset(){
  if(active.isEmpty()||!flushEdits())return;
  QDialog dialog(this);dialog.setWindowTitle("Save look");dialog.setMinimumWidth(380);QVBoxLayout layout(&dialog);layout.setContentsMargins(24,22,24,20);layout.setSpacing(6);
  layout.addWidget(theme::label("Save look","heading"));layout.addWidget(theme::label("Choose which adjustments it should carry."));layout.addSpacing(8);
  QLineEdit name;name.setPlaceholderText("Name");layout.addWidget(&name);layout.addSpacing(6);
  const QStringList keys{"exposure","saturation","tone","color","creative"},labels{"Exposure","Saturation","Tone and curves","Color and B&W","Grain and LUT"};QList<QCheckBox*> boxes;
  for(int i=0;i<keys.size();++i){auto b=new Switch(labels[i]);b->setChecked(i!=0);layout.addWidget(b);boxes<<b;}
  layout.addSpacing(8);QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout.addWidget(&buttons);auto ok=buttons.button(QDialogButtonBox::Save);ok->setEnabled(false);connect(&name,&QLineEdit::textChanged,ok,[ok](const QString& s){ok->setEnabled(!s.trimmed().isEmpty());});
  connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
  if(dialog.exec()!=QDialog::Accepted)return;
  QJsonObject values;try{const auto all=workflow::read(db,active);for(int i=0;i<keys.size();++i)if(boxes[i]->isChecked())values.insert(keys[i],all.value(keys[i]));}catch(const std::exception& e){fail(QString::fromUtf8(e.what()));return;}
  QString path=QFileDialog::getSaveFileName(this,"Save look",presetDir()+"/"+QFileInfo(name.text().trimmed()).fileName()+".json","Framebath looks (*.json)");if(path.isEmpty())return;
  QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)||f.write(QJsonDocument(QJsonObject{{"version",1},{"name",name.text().trimmed()},{"adjustments",values}}).toJson())<0||!f.commit())fail("The look could not be saved");else{notify("Look saved");rebuildUserLooks();}
 }
 // Returns the adjustments in a preset file, or an empty object with the reason in `error`.
 static QJsonObject readPreset(const QString& path,QString& error,QString* name=nullptr){
  QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>32*1024*1024){error="Cannot read this look";return {};}
  auto o=QJsonDocument::fromJson(f.readAll()).object();if(o.value("version").toInt()!=1){error="This look was made for a different version";return {};}
  if(name)*name=o.value("name").toString();auto vals=o.value("adjustments").toObject();vals.remove("geometry");return vals;
 }
 void applyPreset(){
  if(!flushEdits())return;QString path=QFileDialog::getOpenFileName(this,"Apply look to selected photos",presetDir(),"Framebath looks (*.json)");if(path.isEmpty())return;
  QString error;auto vals=readPreset(path,error);if(!error.isEmpty())fail(error);else applyAdjustments(vals,"Look");
 }
 LookTile* addLook(QGridLayout* grid,int index,const QString& name,const QString& tip,const QJsonObject& patch,const QString& file={}){
  auto tile=new LookTile(name,tip);grid->addWidget(tile,index/2,index%2);looks.append({tile,patch,file});
  connect(tile,&QAbstractButton::clicked,this,[this,patch,name]{applyAdjustments(patch,name);});return tile;
 }
 void rebuildUserLooks(){
  for(int i=int(looks.size())-1;i>=0;--i)if(!looks[i].file.isEmpty()){delete looks[i].tile;looks.removeAt(i);}
  int n=0;for(const auto& info:QDir(presetDir()).entryInfoList({"*.json"},QDir::Files,QDir::Name|QDir::IgnoreCase)){
   QString error,name;auto patch=readPreset(info.absoluteFilePath(),error,&name);if(!error.isEmpty()||patch.isEmpty())continue;const auto path=info.absoluteFilePath();if(name.isEmpty())name=info.completeBaseName();
   auto tile=addLook(userLooks,n++,name,"Apply to selected photos. Right-click for more.",patch,path);tile->setContextMenuPolicy(Qt::CustomContextMenu);
   connect(tile,&QWidget::customContextMenuRequested,this,[this,tile,path,name](QPoint at){QMenu menu;prepareMenu(&menu);auto remove=menu.addAction("Move look to trash");if(menu.exec(tile->mapToGlobal(at))==remove){if(QFile::moveToTrash(path)){notify("Moved “"+name+"” to trash");QTimer::singleShot(0,this,[this]{rebuildUserLooks();});}else fail("The look could not be moved to trash");}});
  }
  noLooks->setVisible(n==0);lookTimer.start();
 }
 // Render every look on the current photo. Runs on the edit thread, one small job at a time, so slider edits can slip in between.
 void renderLooks(){
  const auto ticket=++lookTicket;if(!toolVisible(Film)||rawPreview.isNull())return;
  const auto base=rawPreview.scaled(300,300,Qt::KeepAspectRatio,Qt::SmoothTransformation);const QJsonObject now{{"exposure",ev->value()},{"saturation",sat->value()},{"tone",toneData()},{"color",colorData()},{"creative",creativeData()}};
  const int oldEv=renderedEv,oldSat=renderedSat;const auto g=geometry;const auto space=monitorSpace;
  for(const auto& look:looks){
   auto edits=now;for(auto it=look.patch.begin();it!=look.patch.end();++it)edits.insert(it.key(),it.value());auto tile=look.tile;
   QMetaObject::invokeMethod(editWorker,[this,ticket,base,edits,oldEv,oldSat,g,space,tile]{
    if(ticket!=lookTicket)return;QImage out;
    try{auto e=decodeExportEdits(edits,false);e.grain.amount=0; // finer than a thumbnail can show
     out=editPreview(base,e.tone,e.color,e.cube,e.grain,e.lutStrength,false,(edits.value("exposure").toInt()-oldEv)/100.,oldSat,edits.value("saturation").toInt(),1);
     out=displayConvert(applyGeometry(out,g),space).convertToFormat(QImage::Format_RGB32);}catch(const std::exception&){return;}
    QMetaObject::invokeMethod(this,[this,ticket,tile,out]{if(ticket==lookTicket&&tile)tile->setImage(out);},Qt::QueuedConnection);
   },Qt::QueuedConnection);
  }
 }
 void buildFilm(QVBoxLayout* page){
  auto gallery=[](Section* s){auto g=new QGridLayout;g->setHorizontalSpacing(10);g->setVerticalSpacing(4);g->setColumnStretch(0,1);g->setColumnStretch(1,1);s->body->addLayout(g);return g;};
  auto built=section(page,"Film looks");auto grid=gallery(built);grid->setObjectName("builtInLooks");
  addLook(grid,0,"No look","Clears tone, color, grain and LUT on the selected photos. Undo is available.",{{"tone",""},{"color",""},{"creative",""}});
  int n=1;for(auto v:{filmPreset::HP5::Minus,filmPreset::HP5::Standard,filmPreset::HP5::Plus})
   addLook(grid,n++,filmPreset::name(v),filmPreset::description(v)+"\nReplaces tone, color, grain and LUT; keeps exposure, saturation and crop.\nAn interpretation of third-party Capture One styles, not a calibrated match.",filmPreset::hp5(v));
  auto own=section(page,"Your looks");userLooks=gallery(own);noLooks=theme::label("Save the current adjustments to reuse them here.");noLooks->setWordWrap(true);own->body->addWidget(noLooks);
  auto actions=theme::row(8);auto saveLook=theme::button("Save look…"),open=theme::button("Open file…");actions->addWidget(saveLook,1);actions->addWidget(open,1);own->body->addSpacing(10);own->body->addLayout(actions);
  connect(saveLook,&QPushButton::clicked,this,[this]{savePreset();});connect(open,&QPushButton::clicked,this,[this]{applyPreset();});

  auto grainSection=section(page,"Film grain");creativeSliders=QList<QSlider*>(4,nullptr);
  auto creativeRow=[this](Section* s,int i,const QString& name,int def){auto r=s->add(new SliderRow(name,0,100,def));creativeSliders[i]=r->slider;connect(r->slider,&QSlider::valueChanged,this,[this,i](int v){int* fields[]={&grain.amount,&grain.size,&grain.rough,&lutStrength};*fields[i]=v;saveCreative();});};
  creativeRow(grainSection,0,"Amount",0);creativeRow(grainSection,1,"Size",25);creativeRow(grainSection,2,"Roughness",50);
  grainColor=new Switch("Colored grain");grainSection->body->addWidget(grainColor);connect(grainColor,&QCheckBox::toggled,this,[this,grainSection](bool b){grain.colored=b;grainSection->refresh();saveCreative();});
  grainSection->extraModified=[this]{return grain.colored;};grainSection->onReset=[this]{grainColor->setChecked(false);};

  auto lut=section(page,"LUT");lutLabel=theme::label("No LUT loaded");lut->body->addWidget(lutLabel);lut->body->addSpacing(4);creativeRow(lut,3,"Intensity",100);
  auto lutActions=theme::row(8);auto choose=theme::button("Load .cube…"),clear=theme::button("Remove");lutActions->addWidget(choose,1);lutActions->addWidget(clear,1);lut->body->addSpacing(6);lut->body->addLayout(lutActions);
  connect(choose,&QPushButton::clicked,this,[this]{if(active.isEmpty())return;auto path=QFileDialog::getOpenFileName(this,"Load 3D LUT",{},"Cube LUT (*.cube)");if(path.isEmpty())return;QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>32*1024*1024){fail("Cannot read LUT");return;}auto text=QString::fromUtf8(f.readAll());try{std::istringstream in(text.toStdString());auto next=Cube::read(in);cube=std::move(next);lutText=text;showLut();saveCreative();}catch(const std::exception &e){fail(QString::fromUtf8(e.what()));}});
  connect(clear,&QPushButton::clicked,this,[this]{cube=Cube{};lutText.clear();showLut();saveCreative();});page->addStretch();
 }
 void showLut(){lutLabel->setText(cube.n?QString("%1³ LUT loaded").arg(cube.n):"No LUT loaded");}
 void scheduleEdit(){draft=true;settleTimer.start();if(!editTimer.isActive())editTimer.start();}
 void processTone(){
  if(rawPreview.isNull()||closing)return;
  if(editBusy){editPending=true;return;}
  editBusy=true;editPending=false;
  const auto source=rawPreview;const auto generation=sourceGeneration;const bool useGpu=gpuToggle&&gpuToggle->isChecked();
  auto t=tone;auto c=color;auto g=grain;auto l=cube;int strength=lutStrength;
  const double delta=(ev->value()-renderedEv)/100.;
  const int oldSat=renderedSat,newSat=sat->value();
  const bool proxy=delta!=0||oldSat!=newSat;
  const bool fast=draft||proxy;
  // If saturation was completely removed, neutral pixels are a better proxy.
  const bool useBaseline=proxy&&oldSat==-100&&!baseline.isNull();
  const auto input=useBaseline?baseline:source;
  const double previewDelta=useBaseline?ev->value()/100.:delta;
  const int previewOldSat=useBaseline?0:oldSat;
  QMetaObject::invokeMethod(editWorker,[this,input,generation,t,c,g,l=std::move(l),strength,fast,previewDelta,previewOldSat,newSat,proxy,useGpu]{
   QImage result;QString error,backend="CPU";QElapsedTimer timer;timer.start();
   const int requested=framebathInt("FRAMEBATH_PREVIEW_THREADS","HALIDE_PREVIEW_THREADS","PHOTO_PREVIEW_THREADS");
   const unsigned threads=requested>0?unsigned(std::clamp(requested,1,16)):0;
   try{
    auto source=fast?draftCache.get(input):input;
    if(useGpu){if(!gpu)gpu=std::make_unique<GpuPreview>();result=gpu->edit(source,t,c,l,g,strength,previewDelta,previewOldSat,newSat);backend=gpu->backend();}
    else backend="CPU · GPU disabled";
    if(result.isNull())result=editPreview(source,t,c,l,g,strength,false,previewDelta,previewOldSat,newSat,threads);
   }catch(const std::exception &e){error=QString::fromUtf8(e.what());}
   const auto ms=timer.elapsed();
   QMetaObject::invokeMethod(this,[this,result,error,generation,proxy,fast,ms,backend]{
    editBusy=false;if(closing)return;
    if(generation==sourceGeneration){
     if(!error.isEmpty())fail(error);
     else if(!result.isNull()){const bool first=image.isNull();image=result;gpuStatus->setText("Rendered on "+backend);if(first)refreshCrop();showImage(false);if(framebathFlag("FRAMEBATH_PREVIEW_TIMING","HALIDE_PREVIEW_TIMING","PHOTO_PREVIEW_TIMING"))qInfo()<<(fast?"Draft":"Settled")<<"edit:"<<ms<<"ms"<<result.size()<<backend;if(proxy)status->setText("Approximate preview · rendering");}
    }
    if(editPending)processTone();
   },Qt::QueuedConnection);
  },Qt::QueuedConnection);
 }
 void buildProof(QVBoxLayout* page){
  auto monitor=section(page,"Monitor profile");auto label=theme::label("sRGB");label->setWordWrap(true);monitor->body->addWidget(label);monitor->body->addSpacing(6);
  auto row=theme::row(8);auto pick=theme::button("Load ICC…"),reset=theme::button("Use sRGB");row->addWidget(pick,1);row->addWidget(reset,1);monitor->body->addLayout(row);
  connect(pick,&QPushButton::clicked,this,[this,label]{auto path=QFileDialog::getOpenFileName(this,"Select RGB monitor profile",{},"ICC profiles (*.icc *.icm)");if(path.isEmpty())return;try{monitorSpace=readRgbIcc(path);label->setText(QFileInfo(path).fileName());showImage();}catch(const std::exception& e){fail(QString::fromUtf8(e.what()));}});
  connect(reset,&QPushButton::clicked,this,[this,label]{monitorSpace=QColorSpace::SRgb;label->setText("sRGB");showImage();});

  auto proof=section(page,"Soft proof");auto file=theme::label("No output profile loaded");file->setWordWrap(true);auto proofPick=theme::button("Load output ICC…");auto proofToggle=new Switch("Soft proof");auto gamutToggle=new Switch("Gamut warning");auto intents=new Choice({"Perceptual","Relative colorimetric","Saturation","Absolute colorimetric"});intents->setCurrentIndex(1);intents->setAccessibleName("Rendering intent");
  proofToggle->setEnabled(false);gamutToggle->setEnabled(false);
  proof->body->addWidget(file);proof->body->addSpacing(6);proof->body->addWidget(proofPick);proof->body->addSpacing(6);proof->body->addWidget(proofToggle);proof->body->addWidget(gamutToggle);proof->body->addSpacing(6);proof->body->addWidget(theme::label("Rendering intent"));proof->body->addSpacing(4);proof->body->addWidget(intents);
  connect(proofPick,&QPushButton::clicked,this,[this,file,proofToggle,gamutToggle]{auto path=QFileDialog::getOpenFileName(this,"Select output ICC",{},"ICC profiles (*.icc *.icm)");if(path.isEmpty())return;try{QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>16*1024*1024)throw std::runtime_error("Cannot read proof profile");auto b=f.readAll();std::vector<unsigned char> v(b.begin(),b.end());auto p=icc::read(v);proofProfile=std::move(v);file->setText(QFileInfo(path).fileName());proofToggle->setEnabled(true);gamutToggle->setEnabled(true);showImage();}catch(const std::exception& e){fail(QString::fromUtf8(e.what()));}});
  connect(proofToggle,&QCheckBox::toggled,this,[this](bool b){proofEnabled=b;showImage();});connect(gamutToggle,&QCheckBox::toggled,this,[this](bool b){gamutEnabled=b;showImage();});connect(intents,&QComboBox::currentIndexChanged,this,[this](int i){proofIntent=i;showImage();});

  auto performance=section(page,"Performance");gpuToggle=new Switch("GPU preview (OpenCL)");gpuToggle->setChecked(qEnvironmentVariable(framebathEnvKey("FRAMEBATH_GPU","HALIDE_GPU"))!="0");performance->body->addWidget(gpuToggle);
  gpuStatus=theme::label("No edits rendered yet");gpuStatus->setWordWrap(true);performance->body->addWidget(gpuStatus);connect(gpuToggle,&QCheckBox::toggled,this,[this]{if(!active.isEmpty())processTone();});

  auto test=section(page,"Conversion test");auto note=theme::label("Saves the preview as a tagged Adobe RGB PNG, to check how other software reads it. Not a full export.");note->setWordWrap(true);auto adobe=theme::button("Save test image…");test->body->addWidget(note);test->body->addSpacing(8);test->body->addWidget(adobe);
  connect(adobe,&QPushButton::clicked,this,[this]{if(image.isNull())return;auto test=displayConvert(applyGeometry(image,geometry),QColorSpace(QColorSpace::AdobeRgb));if(test.isNull()){fail("Adobe RGB conversion failed");return;}auto path=QFileDialog::getSaveFileName(this,"Save tagged preview test (not full RAW export)",{},"PNG (*.png)");if(path.isEmpty())return;QSaveFile file(path);if(!file.open(QIODevice::WriteOnly)||!test.save(&file,"PNG")||!file.commit())fail("The test image could not be saved");else notify("Test image saved");});
  page->addStretch();
 }

 std::array<int*,9> toneFields(){return {&tone.contrast,&tone.brightness,&tone.highlights,&tone.shadows,&tone.whites,&tone.blacks,&tone.black,&tone.white,&tone.mid};}
 QString toneData(){return encodeTone(tone);}
 void saveTone(){if(loading||active.isEmpty())return;markDirty(2);scheduleEdit();}
 void markDirty(int mask){dirty|=mask;saveTimer.start();}
 // Name an edit after what changed ("Contrast +20"), so the history reads as steps rather than categories.
 QString describeEdit(const QJsonObject& old){
  QStringList out;auto row=[](QSlider* s){return static_cast<SliderRow*>(s->parentWidget());};
  auto say=[&](QSlider* s,const QString& prefix={}){auto r=row(s);out<<(prefix.isEmpty()?r->title():prefix+" "+r->title().toLower())+" "+r->valueText();};
  if(dirty&1){if(old.value("exposure").toInt()!=ev->value())say(ev);if(old.value("saturation").toInt()!=sat->value())say(sat);}
  if(dirty&2){auto t=decodeTone(old.value("tone").toString());int was[]={t.contrast,t.brightness,t.highlights,t.shadows,t.whites,t.blacks,t.black,t.white,t.mid};for(int i=0;i<9;++i)if(was[i]!=*toneFields()[i])say(toneSliders[i]);if(t.curves!=tone.curves||t.custom!=tone.custom)out<<"Curve";}
  if(dirty&4){
   const auto now=color;color=decodeColor(old.value("color").toString());QList<int> was;for(auto p:colorFields())was<<*p;const bool mono=color.mono;color=now;const auto fields=colorFields();
   const QStringList hues{"Red","Yellow","Green","Cyan","Blue","Magenta"},zones{"Shadow","Midtone","Highlight"};
   if(mono!=bool(color.mono))out<<(color.mono?"Black & white on":"Black & white off");
   for(int i=0;i<fields.size();++i)if(was[i]!=*fields[i])say(colorSliders[i],i>=30?"B&W":i>=24?zones[(i-24)/2]:i>=6?hues[(i-6)/3]:i>=3?"B&W":QString());
  }
  if(dirty&8){auto o=QJsonDocument::fromJson(old.value("creative").toString().toUtf8()).object();int was[]={o.value("amount").toInt(),o.value("size").toInt(25),o.value("roughness").toInt(50),o.value("strength").toInt(100)};for(int i=0;i<4;++i)if(was[i]!=creativeSliders[i]->value())say(creativeSliders[i],i<3?"Grain":"LUT");if(o.value("colored").toBool()!=grain.colored)out<<"Grain color";if(o.value("lut").toString()!=lutText)out<<(lutText.isEmpty()?"LUT removed":"LUT loaded");}
  if(dirty&16){auto g=Geometry::fromData(old.value("geometry").toString());if(g.turns!=geometry.turns)out<<"Rotate";else if(g.crop!=geometry.crop)out<<"Crop";if(g.angle!=geometry.angle)say(straighten);}
  if(out.isEmpty())return "Adjustment";if(out.size()>2)return QString("%1 and %2 more").arg(out[0]).arg(out.size()-1);return out.join(", ");
 }
 bool flushEdits(){
  saveTimer.stop();if(!dirty||active.isEmpty())return true;QJsonObject patch;
  if(dirty&1){patch.insert("exposure",ev->value());patch.insert("saturation",sat->value());}
  if(dirty&2){patch.insert("tone",toneData());}
  if(dirty&4){patch.insert("color",colorData());}
  if(dirty&8){patch.insert("creative",creativeData());}
  if(dirty&16){patch.insert("geometry",geometry.data());}
  try{workflow::Transaction tx(db);workflow::record(db,active,patch,describeEdit(workflow::read(db,active)));tx.commit();dirty=0;rebuildHistory();return true;}
  catch(const std::exception& e){fail(QString::fromUtf8(e.what()));return false;}
 }
 QStringList selectedPaths(){
  QStringList paths;for(auto item:browser->selectedItems())paths<<item->data(film::Path).toString();
  if(paths.isEmpty()&&!active.isEmpty())paths<<active;paths.removeDuplicates();return paths;
 }
 void applyAdjustments(const QJsonObject& patch,const QString& label){
  if(!flushEdits())return;auto paths=selectedPaths();if(paths.isEmpty()||patch.isEmpty())return;
  try{workflow::Transaction tx(db);int changed=0;for(auto path:paths)changed+=workflow::record(db,path,patch,label);tx.commit();select();notify(changed>1?QString("%1 · %2 photos updated").arg(label).arg(changed):label);}
  catch(const std::exception& e){QMessageBox::warning(this,label,QString::fromUtf8(e.what()));}
 }
 void copyAdjustments(){
  if(active.isEmpty()||!flushEdits())return;
  try{
   auto values=workflow::read(db,active);QDialog dialog(this);dialog.setWindowTitle("Copy adjustments");dialog.setMinimumWidth(340);QVBoxLayout layout(&dialog);layout.setContentsMargins(24,22,24,20);layout.setSpacing(6);layout.addWidget(theme::label("Copy adjustments","heading"));layout.addSpacing(6);
   QList<QCheckBox*> boxes;QStringList labels{"Exposure","Saturation","Tone and curves","Color and B&W","Grain and LUT","Crop and rotation"};
   for(int i=0;i<labels.size();++i){auto b=new Switch(labels[i]);b->setChecked(i!=5);boxes<<b;layout.addWidget(b);}
   layout.addSpacing(8);QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons.button(QDialogButtonBox::Ok)->setText("Copy");layout.addWidget(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
   if(dialog.exec()!=QDialog::Accepted)return;QJsonObject next;
   for(int i=0;i<boxes.size();++i)if(boxes[i]->isChecked())next.insert(workflow::keys[i],values.value(workflow::keys[i]));
   copiedEdits=next;notify("Adjustments copied");
  }catch(const std::exception& e){QMessageBox::warning(this,"Copy adjustments",QString::fromUtf8(e.what()));}
 }
 void undoEdit(bool redo){
  if(active.isEmpty()||!flushEdits())return;
  try{if(workflow::step(db,active,redo)){select();notify(redo?"Adjustment redone":"Adjustment undone");}else notify(redo?"Nothing to redo":"Nothing to undo");}
  catch(const std::exception& e){QMessageBox::warning(this,"Edit history",QString::fromUtf8(e.what()));}
 }
 // Newest first, ending with the state the history starts from. Clicking a row steps the photo to that point.
 void rebuildHistory(){
  if(!toolVisible(History))return;QSignalBlocker block(historyList);historyList->clear();if(active.isEmpty())return;
  QSqlQuery q(db);q.prepare("SELECT label,created,applied FROM edit_history WHERE path=? ORDER BY id DESC");q.addBindValue(active);if(!q.exec()){fail(q.lastError().text());return;}
  int current=-1;while(q.next()){
   auto when=QDateTime::fromString(q.value(1).toString(),"yyyy-MM-dd HH:mm:ss");when.setTimeSpec(Qt::UTC);when=when.toLocalTime();const bool applied=q.value(2).toBool();
   auto item=new QListWidgetItem(q.value(0).toString(),historyList);item->setToolTip(when.toString("d MMM yyyy, HH:mm:ss"));if(!applied)item->setForeground(QColor("#6F6F6F"));else if(current<0)current=historyList->count()-1;
  }
  new QListWidgetItem("Start",historyList);if(current<0)current=historyList->count()-1;historyList->setCurrentRow(current);historyList->setProperty("at",current);
 }
 void goToHistory(int row){
  if(active.isEmpty()||!flushEdits())return;int at=historyList->property("at").toInt();
  try{for(;at<row;++at)if(!workflow::step(db,active,false))break;for(;at>row;--at)if(!workflow::step(db,active,true))break;}catch(const std::exception& e){fail(QString::fromUtf8(e.what()));}
  select();
 }
 void buildHistory(QVBoxLayout* page){
  auto title=new QLabel("History");title->setFont(theme::font(13,QFont::DemiBold));title->setContentsMargins(16,12,0,4);page->addWidget(title);
  historyList=new QListWidget;historyList->setObjectName("history");historyList->setAccessibleName("Edit history");historyList->setMinimumHeight(360);auto l=new QVBoxLayout;l->setContentsMargins(8,0,8,8);l->addWidget(historyList);page->addLayout(l,1);
  connect(historyList,&QListWidget::itemClicked,this,[this](QListWidgetItem* i){goToHistory(historyList->row(i));});
 }
 void backupCatalog(){
  if(!flushEdits())return;auto path=QFileDialog::getSaveFileName(this,"Back up catalog",QFileInfo(db.databaseName()).absolutePath()+"/catalog-backup-"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss")+".sqlite","SQLite catalog (*.sqlite)",nullptr,QFileDialog::DontConfirmOverwrite);
  if(path.isEmpty())return;if(!path.endsWith(".sqlite",Qt::CaseInsensitive))path+=".sqlite";
  try{workflow::backup(db,path);QMessageBox::information(this,"Catalog backup","Catalog and edit history saved. Original photographs and external preset files are not included.");}
  catch(const std::exception& e){QMessageBox::warning(this,"Catalog backup",QString::fromUtf8(e.what()));}
 }
 static void prepareMenu(QMenu* m){m->setWindowFlags(m->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);m->setAttribute(Qt::WA_TranslucentBackground);}
 void showShortcuts(){
  QDialog dialog(this);dialog.setWindowTitle("Keyboard shortcuts");QVBoxLayout layout(&dialog);layout.setContentsMargins(28,24,28,24);layout.setSpacing(14);layout.addWidget(theme::label("Keyboard shortcuts","heading"));
  QHBoxLayout columns;columns.setSpacing(48);layout.addLayout(&columns);
  auto block=[&](const QString& title,const QString& note,const QList<QPair<QString,QString>>& keys){
   auto w=new QWidget;auto l=theme::column(w,{},6);auto t=new QLabel(title);t->setFont(theme::font(13,QFont::DemiBold));l->addWidget(t);if(!note.isEmpty())l->addWidget(theme::label(note));
   auto grid=new QGridLayout;grid->setHorizontalSpacing(16);grid->setVerticalSpacing(7);int r=0;for(auto& [k,what]:keys){auto key=new QLabel(k);key->setAlignment(Qt::AlignCenter);key->setStyleSheet("background:#303030;border-radius:5px;padding:3px 8px;font-size:12px;");grid->addWidget(key,r,0,Qt::AlignLeft);grid->addWidget(new QLabel(what),r++,1);}grid->setColumnStretch(1,1);l->addLayout(grid);l->addStretch();columns.addWidget(w);
  };
  QList<QPair<QString,QString>> q;for(auto& e:quickEdits)q<<qMakePair(QKeySequence(e.key).toString(),e.row->title());
  block("Quick edit","Hold a key and drag on the photo, or scroll.",q);
  block("Photo","",{{"B","Before / after"},{"V","Split view"},{"C","Crop"},{"Z","Fit / actual pixels"},{"1 – 5","Rate"},{"0","Clear rating"}});
  block("Workspace","",{{"G","Grid / single photo"},{"F","Focus on the photo"},{"F11","Full screen"},{"Ctrl+Z","Undo"},{"Ctrl+Shift+C","Copy adjustments"},{"Ctrl+Shift+V","Paste adjustments"}});
  dialog.exec();
 }
 void buildMenus(){
  auto file=menus->addMenu("&File"),edit=menus->addMenu("&Edit"),view=menus->addMenu("&View"),help=menus->addMenu("&Help");for(auto m:{file,edit,view,help})prepareMenu(m);
  auto add=[this](QMenu* menu,const QString& title,const QList<QKeySequence>& keys,auto fn){auto action=menu->addAction(title);action->setShortcuts(keys);connect(action,&QAction::triggered,this,fn);addAction(action);return action;};
  add(file,"Import photos…",{QKeySequence("Ctrl+O")},[this]{import();});
  add(file,"Import folder…",{QKeySequence("Ctrl+Shift+O")},[this]{importFolder();});
  add(file,"Export selected…",{QKeySequence("Ctrl+Shift+E"),QKeySequence("Ctrl+E")},[this]{exportPhoto();});
  file->addSeparator();add(file,"Back up catalog…",{},[this]{backupCatalog();});
  file->addSeparator();add(file,"Quit",{QKeySequence("Ctrl+Q")},[this]{close();});
  add(edit,"Undo adjustment",{QKeySequence("Ctrl+Z")},[this]{undoEdit(false);});
  add(edit,"Redo adjustment",{QKeySequence("Ctrl+Shift+Z")},[this]{undoEdit(true);});
  add(edit,"Edit history",{},[this]{openTool(History);});edit->addSeparator();
  add(edit,"Copy adjustments…",{QKeySequence("Ctrl+Shift+C")},[this]{copyAdjustments();});
  add(edit,"Paste adjustments",{QKeySequence("Ctrl+Shift+V")},[this]{pasteAdjustments();});
  add(edit,"Reset adjustments",{},[this]{resetAll();});
  add(view,"Fit image",{QKeySequence("Ctrl+0")},[this]{viewer->fit();});
  add(view,"Actual pixels",{QKeySequence("Ctrl+1")},[this]{viewer->oneToOne();});
  add(view,"Toggle fit / actual pixels",{QKeySequence("Z")},[this]{if(viewer->isFit())viewer->oneToOne();else viewer->fit();});
  add(view,"Before / after",{QKeySequence("B"),QKeySequence("Ctrl+B")},[this]{before->toggle();});
  add(view,"Split view",{QKeySequence("V")},[this]{splitButton->toggle();});
  add(view,"Crop",{QKeySequence("C")},[this]{if(cropMode)openTool(Adjust);else openTool(CropTool);});
  view->addSeparator();
  gridAction=add(view,"Photo grid",{QKeySequence("G")},[this]{setGrid(gridAction->isChecked());});gridAction->setCheckable(true);
  auto panel=[&](const QString& name,const QKeySequence& key,auto fn){auto a=view->addAction(name);a->setCheckable(true);a->setChecked(true);a->setShortcut(key);addAction(a);connect(a,&QAction::toggled,this,fn);return a;};
  showTools=panel("Editing tools",QKeySequence("Ctrl+T"),[this](bool on){setToolsOpen(on);});
  showStrip=panel("Catalog filmstrip",QKeySequence("Ctrl+Shift+B"),[this](bool on){filmPanel->setVisible(on||gridMode);});
  add(view,"Focus on the photo",{QKeySequence("F")},[this]{const bool on=!(showTools->isChecked()||showStrip->isChecked());showTools->setChecked(on);showStrip->setChecked(on);if(on)browser->setFocus();else canvas->setFocus();});
  add(view,"Full screen",{QKeySequence("F11")},[this]{setWindowState(windowState()^Qt::WindowFullScreen);});
  view->addSeparator();
  toolsRight=view->addAction("Tools on the right");toolsRight->setCheckable(true);connect(toolsRight,&QAction::toggled,this,[this](bool on){placeTools(on);});
  auto canvasMenu=view->addMenu("Canvas color");prepareMenu(canvasMenu);surrounds=new QActionGroup(this);
  const std::pair<const char*,const char*> colors[]={{"Near black","#121212"},{"Dark grey","#3A3A3A"},{"Middle grey","#777777"},{"White","#FFFFFF"}};
  for(auto [name,value]:colors){auto a=canvasMenu->addAction(name);a->setCheckable(true);a->setData(value);surrounds->addAction(a);}
  connect(surrounds,&QActionGroup::triggered,this,[this](QAction* a){canvas->setSurround(QColor(a->data().toString()));});surrounds->actions().first()->setChecked(true);
  add(view,"Reset workspace layout",{},[this]{setGrid(false);showTools->setChecked(true);showStrip->setChecked(true);toolsRight->setChecked(false);defaultSizes();});
  add(help,"Keyboard shortcuts",{QKeySequence("?"),QKeySequence("F1")},[this]{showShortcuts();});
  add(help,"About Framebath",{},[this]{QMessageBox::about(this,"Framebath",QString("Framebath %1\nExecutable: %2\nCatalog: %3").arg(qApp->applicationVersion(),qApp->applicationFilePath(),db.databaseName()));});
  for(int n=0;n<=5;++n)connect(new QShortcut(QKeySequence(QString::number(n)),this),&QShortcut::activated,this,[this,n]{rate(n);});
 }
 void loadTone(QString data){tone=decodeTone(data);auto fields=toneFields();for(int i=0;i<9;++i){toneSliders[i]->setValue(*fields[i]);*fields[i]=toneSliders[i]->value();}curve->update();curveSection->refresh();}
 void acceptRender(const Result& r,const QString& imageKey,const QString& neutralKey,int exposure,int saturation){
  rawPreview=r.image;baseline=r.baseline;rawKey=imageKey;baselineKey=neutralKey;
  renderedEv=exposure;renderedSat=saturation;++sourceGeneration;
  processTone();lookTimer.start();status->setText((detailMode?QString("Full detail"):QString("Preview"))+QString(" · %1 × %2").arg(rawPreview.width()).arg(rawPreview.height())+(rawPreview.format()==QImage::Format_RGBX32FPx4?" · 32-bit":""));
 }
 void render(){
  if(active.isEmpty()||closing){pending=false;return;}
  const QString path=active,stamp=sourceStamp(path);
  const int exposure=ev->value(),saturation=sat->value();const bool detail=detailMode;
  const bool highPrecision=framebathFlag("FRAMEBATH_HIGH_PRECISION","HALIDE_HIGH_PRECISION","PHOTO_HIGH_PRECISION");
  const auto key=renderKey(stamp,exposure,saturation,detail,highPrecision);
  const auto neutralKey=renderKey(stamp,0,0,detail,highPrecision);
  Result cached;
  cached.image=(!key.isEmpty()&&key==rawKey)?rawPreview:renderCache.get(key);
  cached.baseline=(!neutralKey.isEmpty()&&neutralKey==baselineKey)?baseline:renderCache.get(neutralKey);
  if(key==neutralKey&&!cached.image.isNull())cached.baseline=cached.image;
  if(key==neutralKey&&!cached.baseline.isNull())cached.image=cached.baseline;
  if(!cached.image.isNull()&&!cached.baseline.isNull()){
   pending=false;debounce.stop();acceptRender(cached,key,neutralKey,exposure,saturation);thumbTimer.start();return;
  }
  if(busy){pending=true;return;}
  pending=false;debounce.stop();busy=true;const quint64 ticket=revision;
  status->setText(QString(detail?"Rendering full detail…":"Rendering…"));
  QMetaObject::invokeMethod(worker,[this,path,stamp,ticket,exposure,saturation,detail,key,neutralKey,cached]{
   Result r=cached;QElapsedTimer timer;timer.start();
   try{
    ensureEngine();
    if(r.baseline.isNull())r.baseline=engine->render(path,0,0,detail);
    if(r.image.isNull())r.image=(exposure==0&&saturation==0)?r.baseline:engine->render(path,exposure/100.,saturation,detail);
    if(sourceStamp(path)!=stamp)throw std::runtime_error("Source photograph changed during render; select it again");
   }catch(const std::exception& e){r.error=QString::fromUtf8(e.what());engine.reset();}
   const auto ms=timer.elapsed();
   QMetaObject::invokeMethod(this,[this,path,ticket,r,exposure,saturation,key,neutralKey,detail,ms]{
    busy=false;if(closing)return;
    if(r.error.isEmpty()){renderCache.put(neutralKey,r.baseline);renderCache.put(key,r.image);}
    if(ticket==revision&&path==active){
     if(!r.error.isEmpty()){
      if(detail){detailMode=false;{QSignalBlocker block(detailButton);detailButton->setChecked(false);}fail("Full detail unavailable: "+r.error);++revision;pending=true;}
      else{++sourceGeneration;rawPreview=QImage();baseline=QImage();image=QImage();baselineKey.clear();rawKey.clear();loadScopes({});viewer->clear();viewer->setText("This photo could not be rendered.\n\n"+r.error);status->setText(r.error);}
     }else{
      if(framebathFlag("FRAMEBATH_PREVIEW_TIMING","HALIDE_PREVIEW_TIMING","PHOTO_PREVIEW_TIMING"))qInfo()<<"ART render:"<<ms<<"ms";
      acceptRender(r,key,neutralKey,exposure,saturation);
     }
    }
    if(pending)render();else thumbTimer.start();
   },Qt::QueuedConnection);
  },Qt::QueuedConnection);
 }
 void save(){if(loading||active.isEmpty())return;markDirty(1);++revision;scheduleEdit();debounce.start();}
 void select(){
  auto it=browser->currentItem();if(!it)return;
  if(!flushEdits()){QSignalBlocker block(browser);if(auto old=itemFor(active))browser->setCurrentItem(old);return;}
  const auto path=it->data(film::Path).toString();const bool same=path==active;
  debounce.stop();editTimer.stop();settleTimer.stop();draft=false;++revision;++sourceGeneration;active=path;if(!same)detailMode=false;{QSignalBlocker block(detailButton);detailButton->setChecked(detailMode);}
  loading=true;QSqlQuery q(db);q.prepare("SELECT exposure,saturation,rating,tone,color,creative,geometry FROM photos WHERE path=?");q.addBindValue(active);q.exec();
  if(q.next()){ev->setValue(q.value(0).toInt());sat->setValue(q.value(1).toInt());rating->setValue(q.value(2).toInt());loadTone(q.value(3).toString());loadColor(q.value(4).toString());loadCreative(q.value(5).toString());loadGeometry(q.value(6).toString());}
  loading=false;
  const auto name=QFileInfo(active).fileName();photoName->setText(photoName->fontMetrics().elidedText(name,Qt::ElideMiddle,300));photoName->setToolTip(active);setWindowTitle(name);
  // Undo, redo and looks reload the same photo: keep showing it until the new version is ready.
  if(!same){image=QImage();rawPreview=QImage();baseline=QImage();baselineKey.clear();rawKey.clear();loadScopes({});viewer->clear();viewer->setText("Loading preview…");canvas->crop->setImage({});ratios->button(0)->setChecked(true);canvas->crop->setRatio(0);for(auto& l:looks)if(l.tile)l.tile->setImage({});}
  updateWorkspace();rebuildHistory();render();
 }
 void rate(int stars){
  auto paths=selectedPaths();if(paths.isEmpty())return;
  try{workflow::Transaction tx(db);QSqlQuery q(db);q.prepare("UPDATE photos SET rating=? WHERE path=?");for(const auto& p:paths){q.bindValue(0,stars);q.bindValue(1,p);workflow::run(q);}q.finish();tx.commit();}catch(const std::exception& e){fail(QString::fromUtf8(e.what()));return;}
  rating->setValue(stars);for(auto item:browser->selectedItems())item->setData(film::Rating,stars);
  if(paths.size()>1)notify(QString("%1 photos rated %2").arg(paths.size()).arg(stars));if(stars<filter->value())refresh();
 }
 void loadGeometry(const QString& data){geometry=Geometry::fromData(data);straighten->setValue(geometry.angle);refreshCrop();}
 void saveGeometry(){
  if(loading||active.isEmpty())return;
  markDirty(16);++displaySettingsGeneration;scheduleEdit();refreshCrop();
 }
 // The crop tool shows the whole photo, straightened and rotated but not yet cropped.
 void refreshCrop(){
  if(!cropMode||image.isNull())return;
  try{
   auto g=geometry;g.crop=QRectF(0,0,1,1);auto source=image;if(qMax(source.width(),source.height())>1400)source=source.scaled(1400,1400,Qt::KeepAspectRatio,Qt::SmoothTransformation);
   canvas->crop->setImage(displayConvert(applyGeometry(source,g),monitorSpace).convertToFormat(QImage::Format_RGB32));canvas->crop->setCrop(geometry.crop);
  }catch(const std::exception& e){fail(QString::fromUtf8(e.what()));}
 }
 void setCropMode(bool on){if(cropMode==on)return;cropMode=on;if(on){if(gridMode)setGrid(false);refreshCrop();}else viewer->fit();updateWorkspace();}
 void applyRatio(){
  const int i=ratios->checkedId();auto base=geometrySize(rawPreview.size(),[&]{auto g=geometry;g.crop=QRectF(0,0,1,1);return g;}());
  double r[]={0,base.isEmpty()?1.5:double(base.width())/base.height(),1,5./4,4./3,3./2,16./9};double v=r[qBound(0,i,6)];if(v>0&&i>1&&portrait->isChecked())v=1/v;
  canvas->crop->setRatio(v);if(v>0){geometry.crop=canvas->crop->crop();saveGeometry();}
 }
 void buildCrop(QVBoxLayout* page){
  auto shape=section(page,"Crop");ratios=new QButtonGroup(this);auto host=new QWidget;auto grid=new QGridLayout(host);grid->setContentsMargins(0,0,0,0);grid->setSpacing(6);
  int n=0;for(auto name:{"Free","Original","1 : 1","5 : 4","4 : 3","3 : 2","16 : 9"}){auto b=theme::textTool(name,n==0?"Any shape":n==1?"Keep the photo's own shape":"",true);b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);b->setStyleSheet("QToolButton{background:#262626;min-height:32px;}QToolButton:hover{background:#303030;}QToolButton:checked{background:#F2F2F2;color:#121212;}");ratios->addButton(b,n);grid->addWidget(b,n/3,n%3);++n;}
  ratios->button(0)->setChecked(true);portrait=theme::textTool("Portrait","Turn the chosen shape upright",true);portrait->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);portrait->setStyleSheet("QToolButton{background:#262626;min-height:32px;}QToolButton:hover{background:#303030;}QToolButton:checked{background:#3C3C3C;}");grid->addWidget(portrait,2,1,1,2);
  shape->body->addWidget(host);connect(ratios,&QButtonGroup::idClicked,this,[this]{applyRatio();});connect(portrait,&QToolButton::toggled,this,[this]{if(ratios->checkedId()>1)applyRatio();});
  auto rotation=section(page,"Rotate");straighten=rotation->add(new SliderRow("Straighten",-150,150,0,10))->slider;
  auto row=theme::row(8);auto left=theme::button("Left"),right=theme::button("Right");left->setIcon(theme::icon(theme::Glyph::RotateLeft));right->setIcon(theme::icon(theme::Glyph::RotateRight));for(auto b:{left,right}){b->setIconSize({18,18});row->addWidget(b,1);}rotation->body->addSpacing(6);rotation->body->addLayout(row);
  auto end=new QWidget;auto l=theme::column(end,{16,14,12,14});auto reset=theme::button("Reset crop and rotation");l->addWidget(reset);page->addWidget(end);page->addStretch();
  connect(left,&QPushButton::clicked,this,[this]{if(active.isEmpty())return;geometry.rotate(-1);saveGeometry();});
  connect(right,&QPushButton::clicked,this,[this]{if(active.isEmpty())return;geometry.rotate(1);saveGeometry();});
  connect(straighten,&QSlider::valueChanged,this,[this](int v){geometry.angle=v;saveGeometry();});
  connect(reset,&QPushButton::clicked,this,[this]{if(active.isEmpty())return;ratios->button(0)->setChecked(true);canvas->crop->setRatio(0);loadGeometry({});saveGeometry();});
 }
 void exportPhoto(){
  if(active.isEmpty()||exporting||!flushEdits())return;
  auto paths=selectedPaths();if(paths.isEmpty())return;
  QSettings prefs("Framebath","Framebath");prefs.beginGroup("export");
  QDialog dialog(this);const QString heading=paths.size()==1?QString("Export photo"):QString("Export %1 photos").arg(paths.size());dialog.setWindowTitle(heading);dialog.setMinimumWidth(460);
  QFormLayout form(&dialog);form.setContentsMargins(24,22,24,20);form.setHorizontalSpacing(24);form.setVerticalSpacing(10);form.setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form.setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
  form.addRow(theme::label(heading,"heading"));form.addRow(theme::label(paths.size()==1?QFileInfo(paths.first()).fileName():QString("Each photo keeps its own adjustments.")));
  Choice format;format.addItems({"JPEG · 8-bit","TIFF · 16-bit"});format.setCurrentIndex(qBound(0,prefs.value("format",0).toInt(),1));form.addRow("Format",&format);
  QSpinBox quality;quality.setButtonSymbols(QSpinBox::NoButtons);quality.setRange(1,100);quality.setValue(prefs.value("quality",95).toInt());quality.setEnabled(format.currentIndex()==0);form.addRow("JPEG quality",&quality);
  Choice size;size.addItems({"Original resolution","Fit within dimensions"});size.setCurrentIndex(qBound(0,prefs.value("size",0).toInt(),1));form.addRow("Size",&size);
  QSpinBox width,height;for(auto *v:{&width,&height}){v->setRange(1,30000);v->setButtonSymbols(QSpinBox::NoButtons);v->setSuffix(" px");v->setEnabled(size.currentIndex()==1);}
  width.setValue(prefs.value("width",3000).toInt());height.setValue(prefs.value("height",3000).toInt());form.addRow("Maximum width",&width);form.addRow("Maximum height",&height);
  Choice profile;profile.addItems({"sRGB","Adobe RGB (1998)-compatible","Display P3","ProPhoto-compatible RGB"});profile.setCurrentIndex(qBound(0,prefs.value("profile",0).toInt(),3));form.addRow("Color space",&profile);
  Choice intent;intent.addItems({"Perceptual","Relative colorimetric","Saturation","Absolute colorimetric"});intent.setCurrentIndex(qBound(0,prefs.value("intent",1).toInt(),3));form.addRow("Rendering intent",&intent);
  QSpinBox ppi;ppi.setButtonSymbols(QSpinBox::NoButtons);ppi.setRange(1,1200);ppi.setValue(prefs.value("ppi",300).toInt());ppi.setSuffix(" ppi");form.addRow("Print resolution",&ppi);
  connect(&format,&QComboBox::currentIndexChanged,&dialog,[&](int i){quality.setEnabled(i==0);});
  connect(&size,&QComboBox::currentIndexChanged,&dialog,[&](int i){width.setEnabled(i==1);height.setEnabled(i==1);});
  QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons.button(QDialogButtonBox::Ok)->setText("Export to…");form.addRow(&buttons);
  connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
  if(dialog.exec()!=QDialog::Accepted)return;
  ExportOptions options;options.format=format.currentIndex()==0?ExportFormat::JPEG:ExportFormat::TIFF16;options.quality=quality.value();options.space=static_cast<ExportSpace>(profile.currentIndex());options.intent=intent.currentIndex();options.ppi=ppi.value();
  if(size.currentIndex()==1){options.maxWidth=width.value();options.maxHeight=height.value();}
  const bool jpeg=options.format==ExportFormat::JPEG;const QString suffix=jpeg?".jpg":".tif";
  QString directory=prefs.value("directory",QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString(),single;
  if(paths.size()==1){
   single=QFileDialog::getSaveFileName(this,"Export edited image",QDir(directory).filePath(QFileInfo(paths.first()).completeBaseName()+"-edited"+suffix),jpeg?"JPEG (*.jpg *.jpeg)":"TIFF (*.tif *.tiff)",nullptr,QFileDialog::DontConfirmOverwrite);
   if(single.isEmpty())return;const auto ext=QFileInfo(single).suffix().toLower();if(jpeg?(ext!="jpg"&&ext!="jpeg"):(ext!="tif"&&ext!="tiff"))single+=suffix;
   if(QFileInfo::exists(single)||QFileInfo(single).isSymLink()){QMessageBox::warning(this,"Export","Output already exists. Choose a new filename.");return;}
   directory=QFileInfo(single).absolutePath();
  }else{directory=QFileDialog::getExistingDirectory(this,"Export selected photos to folder",directory);if(directory.isEmpty())return;}
  struct Job{QString source,stamp,output;QJsonObject snapshot;};QList<Job> jobs;QSet<QString> used;
  try{for(auto path:paths)jobs.append(Job{path,sourceStamp(path),single.isEmpty()?workflow::outputName(directory,path,suffix,used):single,workflow::read(db,path)});}
  catch(const std::exception& e){QMessageBox::warning(this,"Export",QString::fromUtf8(e.what()));return;}
  prefs.setValue("format",format.currentIndex());prefs.setValue("quality",quality.value());prefs.setValue("size",size.currentIndex());prefs.setValue("width",width.value());prefs.setValue("height",height.value());prefs.setValue("profile",profile.currentIndex());prefs.setValue("intent",intent.currentIndex());prefs.setValue("ppi",ppi.value());prefs.setValue("directory",directory);
  const bool hp=framebathFlag("FRAMEBATH_HIGH_PRECISION","HALIDE_HIGH_PRECISION","PHOTO_HIGH_PRECISION");
  exporting=true;exportButton->setEnabled(false);exportStatus->setText(QString("Exporting 0 / %1").arg(jobs.size()));
  QMetaObject::invokeMethod(exportWorker,[this,jobs,options,hp]{
   QStringList failures;int completed=0,processed=0;
   for(const auto& job:jobs){
    try{
     if(job.stamp.isEmpty()||sourceStamp(job.source)!=job.stamp)throw std::runtime_error("Source photograph missing or changed");
     auto edits=decodeExportEdits(job.snapshot,hp);
     Engine e;e.start();auto image=e.exportFull(job.source,job.snapshot.value("exposure").toInt()/100.,job.snapshot.value("saturation").toInt());
     if(sourceStamp(job.source)!=job.stamp)throw std::runtime_error("Source photograph changed during export");
     prepareExport(image,edits,options);writeExport(job.output,image,options);++completed;
    }catch(const std::exception& e){failures<<QFileInfo(job.source).fileName()+": "+QString::fromUtf8(e.what());}
    ++processed;QMetaObject::invokeMethod(this,[this,processed,total=jobs.size()]{exportStatus->setText(QString("Exporting %1 / %2").arg(processed).arg(total));},Qt::QueuedConnection);
   }
   QMetaObject::invokeMethod(this,[this,completed,failures,total=jobs.size()]{
    exporting=false;if(closing)return;exportButton->setEnabled(true);exportStatus->setText(QString("Exported %1 / %2").arg(completed).arg(total));
    if(failures.isEmpty())notify(completed==1?QString("Photo exported"):QString("%1 photos exported").arg(completed));
    else{QMessageBox msg(QMessageBox::Warning,"Export finished",QString("Exported %1 of %2 photographs. %3 failed.").arg(completed).arg(total).arg(failures.size()),QMessageBox::Ok,this);msg.setDetailedText(failures.join("\n"));msg.exec();}
   },Qt::QueuedConnection);
  },Qt::QueuedConnection);
 }
 void addFiles(const QStringList &files){if(files.isEmpty())return;if(!db.transaction()){fail(db.lastError().text());return;}QSqlQuery q(db);q.prepare("INSERT OR IGNORE INTO photos(path) VALUES(?)");for(const auto &p:files){q.bindValue(0,QFileInfo(p).absoluteFilePath());if(!q.exec()){db.rollback();fail(q.lastError().text());return;}}if(!db.commit()){db.rollback();fail(db.lastError().text());return;}refresh();}
 void import(){addFiles(QFileDialog::getOpenFileNames(this,"Import photographs",{},"Photographs (*.nef *.NEF *.arw *.ARW *.raf *.RAF *.dng *.DNG *.cr2 *.CR2 *.cr3 *.CR3 *.rw2 *.RW2 *.jpg *.jpeg *.png *.tif *.tiff)"));}
 void importFolder(){QString dir=QFileDialog::getExistingDirectory(this,"Import folder recursively");if(!dir.isEmpty())importPaths({dir});}
 static bool supported(const QString& p){static const QSet<QString> extensions={"nef","arw","raf","dng","cr2","cr3","rw2","jpg","jpeg","png","tif","tiff"};return extensions.contains(QFileInfo(p).suffix().toLower());}
 void importPaths(const QStringList& paths){
  QStringList files;for(const auto& path:paths){if(QFileInfo(path).isDir()){QDirIterator it(path,QDir::Files,QDirIterator::Subdirectories);while(it.hasNext()){auto p=it.next();if(supported(p))files<<p;}}else if(supported(path))files<<path;}
  if(files.isEmpty())notify("No supported photos found there");else addFiles(files);
 }
 void pasteAdjustments(){if(copiedEdits.isEmpty())notify("Copy adjustments from a photo first");else applyAdjustments(copiedEdits,"Paste adjustments");}
 void resetAll(){
  if(active.isEmpty())return;ev->setValue(0);sat->setValue(0);loading=true;loadTone({});loadColor({});loadCreative({});loadGeometry({});loading=false;
  saveTone();saveColor();saveCreative();saveGeometry();viewer->fit();
 }

 // Workspace construction.
 void openTool(int t){
  if(!showTools->isChecked())showTools->setChecked(true);if(auto b=rail->button(t))b->setChecked(true);
  panels->setCurrentIndex(t);setCropMode(t==CropTool&&!active.isEmpty());updateWorkspace();if(t==Film)renderLooks();if(t==History)rebuildHistory();
 }
 int dockWidth=380;
 void setDock(int side){const bool right=toolsRight->isChecked();const int rest=qMax(400,workspaceSplitter->width()-side);workspaceSplitter->setSizes(right?QList<int>{rest,side}:QList<int>{side,rest});}
 void setToolsOpen(bool on){
  if(!on&&adjustPanel->isVisible()){dockWidth=dock->width();if(adjustPanel->isAncestorOf(QApplication::focusWidget()))browser->setFocus();}
  adjustPanel->setVisible(on);dock->setMinimumWidth(on?348:64);dock->setMaximumWidth(on?520:64);setDock(on?dockWidth:64);if(!on)setCropMode(false);if(on&&currentTool()==CropTool)setCropMode(!active.isEmpty());}
 void placeTools(bool right){workspaceSplitter->insertWidget(right?1:0,dock);static_cast<QBoxLayout*>(dock->layout())->setDirection(right?QBoxLayout::RightToLeft:QBoxLayout::LeftToRight);workspaceSplitter->setStretchFactor(0,right?1:0);workspaceSplitter->setStretchFactor(1,right?0:1);defaultSizes();}
 void defaultSizes(){const bool right=toolsRight&&toolsRight->isChecked();const int side=380,rest=qMax(400,width()-side);workspaceSplitter->setSizes(right?QList<int>{rest,side}:QList<int>{side,rest});verticalSplitter->setSizes({qMax(300,height()-46-168),168});}
 void setGrid(bool on){
  if(gridMode==on){gridAction->setChecked(on);return;}gridMode=on;if(on&&cropMode)openTool(Adjust);
  canvas->setVisible(!on);filmPanel->setVisible(on||showStrip->isChecked());browser->setGrid(on);cellSize->setVisible(on);gridAction->setChecked(on);layoutSwitch->set(on?1:0);browser->setFocus();
 }
 QWidget* buildHeader(){
  auto h=new QWidget;h->setObjectName("chrome");h->setFixedHeight(46);auto l=new QHBoxLayout(h);l->setContentsMargins(14,0,10,0);l->setSpacing(6);
  auto side=[&](int spacing){auto w=new QWidget;auto r=new QHBoxLayout(w);r->setContentsMargins(0,0,0,0);r->setSpacing(spacing);return std::pair{w,r};};
  auto [left,lr]=side(6);auto mark=new QLabel;QPixmap pm(QSize(22,22)*devicePixelRatioF());pm.setDevicePixelRatio(devicePixelRatioF());pm.fill(Qt::transparent);
  {QPainter p(&pm);p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(Qt::white,2));p.drawRoundedRect(QRectF(2,2,18,18),4.5,4.5);p.drawEllipse(QPointF(11,11),4.2,4.2);}
  mark->setPixmap(pm);lr->addWidget(mark);menus=new QMenuBar;menus->setNativeMenuBar(false);menus->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);lr->addWidget(menus);lr->addStretch();
  auto [mid,mr]=side(12);photoName=new QLabel;photoName->setFont(theme::font(13,QFont::DemiBold));rating=new StarRating("Rate the selected photos (0 – 5)");rating->changed=[this](int v){rate(v);};mr->addWidget(photoName);mr->addWidget(rating);
  auto [right,rr]=side(4);rr->addStretch();exportStatus=theme::label("");rr->addWidget(exportStatus);
  auto undo=theme::tool(theme::Glyph::Undo,"Undo (Ctrl+Z)"),redo=theme::tool(theme::Glyph::Redo,"Redo (Ctrl+Shift+Z)");rr->addWidget(undo);rr->addWidget(redo);rr->addSpacing(6);
  auto import=theme::button("Import");auto menu=new QMenu(import);prepareMenu(menu);menu->addAction("Photos…",this,[this]{this->import();});menu->addAction("Folder…",this,[this]{importFolder();});import->setMenu(menu);
  exportButton=theme::button("Export",true);rr->addWidget(import);rr->addSpacing(2);rr->addWidget(exportButton);
  connect(undo,&QToolButton::clicked,this,[this]{undoEdit(false);});connect(redo,&QToolButton::clicked,this,[this]{undoEdit(true);});connect(exportButton,&QPushButton::clicked,this,[this]{exportPhoto();});
  l->addWidget(left,1);l->addWidget(mid);l->addWidget(right,1);return h;
 }
 QVBoxLayout* addPanel(const QString& name){
  auto page=new QWidget;page->setObjectName("page");auto l=theme::column(page);auto area=new QScrollArea;area->setWidgetResizable(true);area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);area->setWidget(page);area->setAccessibleName(name);area->setFocusPolicy(Qt::NoFocus);panels->addWidget(area);return l;
 }
 QWidget* buildDock(){
  auto d=new QWidget;d->setObjectName("chrome");auto l=new QHBoxLayout(d);l->setContentsMargins(0,0,0,0);l->setSpacing(0);
  auto bar=new QWidget;bar->setFixedWidth(64);auto b=theme::column(bar,{6,4,4,8},4);rail=new QButtonGroup(this);
  const std::pair<QString,theme::Glyph> tools[]={{"Adjust",theme::Glyph::Adjust},{"Color",theme::Glyph::Color},{"Film",theme::Glyph::Film},{"Crop",theme::Glyph::Crop},{"Proof",theme::Glyph::Proof},{"History",theme::Glyph::History}};
  int n=0;for(auto& [name,glyph]:tools){auto t=new QToolButton;t->setObjectName("rail");t->setText(name);t->setIcon(theme::icon(glyph));t->setIconSize({22,22});t->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);t->setCheckable(true);t->setFixedSize(54,50);t->setFocusPolicy(Qt::TabFocus);rail->addButton(t,n++);b->addWidget(t);}
  b->addStretch();auto keys=theme::tool(theme::Glyph::Keyboard,"Keyboard shortcuts (?)");keys->setFixedSize(54,36);b->addWidget(keys);connect(keys,&QToolButton::clicked,this,[this]{showShortcuts();});
  // Clicking the open tool again tucks the panel away and leaves only the rail.
  connect(rail,&QButtonGroup::idClicked,this,[this](int t){if(t==currentTool()&&showTools->isChecked())showTools->setChecked(false);else openTool(t);});
  adjustPanel=new QWidget;auto p=theme::column(adjustPanel);
  auto top=new QWidget;auto t=theme::column(top,{12,2,12,10},4);scopeButton=theme::textTool("Histogram","Choose a scope");scopeButton->setStyleSheet("QToolButton{font-size:12px;color:#A9A9A9;padding:0 6px;}QToolButton:hover{color:#FFFFFF;}");scopeButton->setIcon(theme::icon(theme::Glyph::Chevron));scopeButton->setIconSize({14,14});scopeButton->setLayoutDirection(Qt::RightToLeft);scopeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);scopeButton->setPopupMode(QToolButton::InstantPopup);
  auto scopes=new QMenu(scopeButton);prepareMenu(scopes);int m=0;for(auto name:{"Histogram","Luma waveform","RGB overlay","RGB parade","Vectorscope"}){scopes->addAction(name,this,[this,m]{setScope(m);});++m;}scopeButton->setMenu(scopes);
  auto scopeRow=theme::row(0);scopeRow->addWidget(scopeButton);scopeRow->addStretch();t->addLayout(scopeRow);
  hist=new Histogram;hist->setFixedHeight(112);wave=new Waveform;wave->setObjectName("scopeGraph");wave->hide();t->addWidget(hist);t->addWidget(wave);hist->clipToggled=[this]{clip->toggle();};
  p->addWidget(top);p->addWidget(theme::rule());panels=new QStackedWidget;panels->setObjectName("toolPanels");p->addWidget(panels,1);p->addWidget(theme::rule());
  auto foot=new QWidget;auto f=new QHBoxLayout(foot);f->setContentsMargins(12,8,12,10);f->setSpacing(6);auto copy=theme::button("Copy"),paste=theme::button("Paste"),reset=theme::button("Reset");copy->setToolTip("Copy adjustments (Ctrl+Shift+C)");paste->setToolTip("Paste onto the selected photos (Ctrl+Shift+V)");reset->setToolTip("Reset every adjustment on this photo");for(auto x:{copy,paste,reset})f->addWidget(x,1);p->addWidget(foot);
  connect(copy,&QPushButton::clicked,this,[this]{copyAdjustments();});connect(paste,&QPushButton::clicked,this,[this]{pasteAdjustments();});connect(reset,&QPushButton::clicked,this,[this]{resetAll();});
  l->addWidget(bar);l->addWidget(adjustPanel,1);
  buildAdjust(addPanel("Adjust"));buildColor(addPanel("Color"));buildFilm(addPanel("Film"));buildCrop(addPanel("Crop"));buildProof(addPanel("Proof"));buildHistory(addPanel("History"));rail->button(0)->setChecked(true);
  const std::pair<int,QSlider*> keysFor[]={{Qt::Key_Q,ev},{Qt::Key_W,toneSliders[0]},{Qt::Key_E,toneSliders[2]},{Qt::Key_R,toneSliders[3]},{Qt::Key_T,toneSliders[4]},{Qt::Key_Y,toneSliders[5]},{Qt::Key_A,colorSliders[0]},{Qt::Key_S,colorSliders[1]},{Qt::Key_D,sat}};
  for(auto [key,slider]:keysFor){auto r=static_cast<SliderRow*>(slider->parentWidget());quickEdits.append({key,r});r->hint(QString("Hold %1 and drag on the photo").arg(QKeySequence(key).toString()));}
  return d;
 }
 void buildAdjust(QVBoxLayout* page){
  auto exposure=section(page,"Exposure");auto range=section(page,"Dynamic range");curveSection=section(page,"Curve");auto levels=section(page,"Levels");
  toneSliders=QList<QSlider*>(9,nullptr);
  auto toneRow=[this](Section* s,int i,const QString& name){
   auto r=s->add(new SliderRow(name,i<6?-100:i==6?0:i==7?1:25,i<6?100:i==6?254:i==7?255:400,*toneFields()[i],i==8?100:1));toneSliders[i]=r->slider;
   connect(r->slider,&QSlider::valueChanged,this,[this,i](int v){*toneFields()[i]=v;if(!loading&&i==6&&v>=tone.white)toneSliders[7]->setValue(v+1);if(!loading&&i==7&&v<=tone.black)toneSliders[6]->setValue(v-1);saveTone();});
  };
  ev=exposure->add(new SliderRow("Exposure",-500,500,0,100))->slider;toneRow(exposure,0,"Contrast");toneRow(exposure,1,"Brightness");sat=exposure->add(new SliderRow("Saturation",-100,100))->slider;
  toneRow(range,2,"Highlights");toneRow(range,3,"Shadows");toneRow(range,4,"Whites");toneRow(range,5,"Blacks");
  toneRow(levels,6,"Black point");toneRow(levels,7,"White point");toneRow(levels,8,"Midpoint");
  connect(ev,&QSlider::valueChanged,this,[this]{save();});connect(sat,&QSlider::valueChanged,this,[this]{save();});
  auto channels=new Segments({"RGB","Red","Green","Blue"});auto row=theme::row(4);row->addWidget(channels,1);auto resetCurve=theme::tool(theme::Glyph::Reset,"Reset this channel");resetCurve->setIconSize({16,16});row->addWidget(resetCurve);curveSection->body->addLayout(row);curveSection->body->addSpacing(8);
  curve=new CurveWidget(&tone);curve->setFixedHeight(232);auto inset=new QHBoxLayout;inset->addWidget(curve);curveSection->body->addLayout(inset);
  curve->changed=[this]{curveSection->refresh();saveTone();};curveSection->extraModified=[this]{return !tone.identityCurves();};
  auto clearCurves=[this](std::initializer_list<int> which){for(int c:which)tone.resetCurve(c);curve->drag=-1;curve->update();curveSection->refresh();saveTone();};
  curveSection->onReset=[clearCurves]{clearCurves({0,1,2,3});};connect(resetCurve,&QToolButton::clicked,this,[this,clearCurves]{clearCurves({curve->channel});});
  connect(channels->group,&QButtonGroup::idClicked,this,[this](int c){curve->setChannel(c);});page->addStretch();
 }
 QWidget* buildCanvas(){
  canvas=new Canvas;canvas->setFocusPolicy(Qt::ClickFocus);viewer=canvas->viewer;auto l=canvas->pillLayout;
  fitButton=theme::textTool("Fit","Fit the whole photo (Ctrl+0)",true);actualButton=theme::textTool("100%","Actual pixels (Ctrl+1)",true);zoomLabel=theme::label("");zoomLabel->setFixedWidth(46);zoomLabel->setAlignment(Qt::AlignCenter);
  before=theme::tool(theme::Glyph::Before,"Before (B)",true);splitButton=theme::tool(theme::Glyph::Split,"Split before and after (V)",true);clip=theme::tool(theme::Glyph::Clip,"Show clipping",true);
  detailButton=theme::textTool("Full detail","Render every pixel of the original. Takes longer.",true);
  for(QWidget* w:std::initializer_list<QWidget*>{fitButton,actualButton,zoomLabel})l->addWidget(w);l->addSpacing(4);l->addWidget(theme::rule(true));l->addSpacing(4);for(auto b:{before,splitButton,clip})l->addWidget(b);l->addSpacing(4);l->addWidget(theme::rule(true));l->addSpacing(4);l->addWidget(detailButton);
  connect(fitButton,&QToolButton::clicked,this,[this]{viewer->fit();});connect(actualButton,&QToolButton::clicked,this,[this]{viewer->oneToOne();});
  viewer->zoomChanged=[this]{const bool has=!viewer->referenceSize().isEmpty();const int z=qRound(viewer->zoomPercent());zoomLabel->setText(has?QString("%1%").arg(z):"");fitButton->setChecked(has&&viewer->isFit());actualButton->setChecked(has&&!viewer->isFit()&&z==100);};
  connect(clip,&QToolButton::toggled,this,[this](bool on){hist->setWarning(on);showImage();});
  connect(before,&QToolButton::toggled,this,[this](bool on){if(on)splitButton->setChecked(false);showImage();});connect(splitButton,&QToolButton::toggled,this,[this](bool on){if(on)before->setChecked(false);showImage();});
  connect(detailButton,&QToolButton::toggled,this,[this](bool on){if(active.isEmpty()){QSignalBlocker block(detailButton);detailButton->setChecked(false);return;}detailMode=on;++revision;render();});
  viewer->scrubbing=[this]{return quick!=nullptr;};viewer->scrubbed=[this](double dx){scrub(dx);};
  auto hint=theme::label("Drag the frame to crop");hint->setContentsMargins(8,0,8,0);auto done=theme::button("Done",true);canvas->cropLayout->addWidget(hint);canvas->cropLayout->addWidget(done);connect(done,&QPushButton::clicked,this,[this]{openTool(Adjust);});
  canvas->crop->changed=[this]{geometry.crop=canvas->crop->crop();saveGeometry();};
  auto photos=theme::button("Import photos…",true),folder=theme::button("Import folder…"),clear=theme::button("Clear filters",true);clear->setProperty("clears",true);int at=1;for(auto b:{photos,folder,clear})canvas->emptyActions->insertWidget(at++,b);
  connect(photos,&QPushButton::clicked,this,[this]{import();});connect(folder,&QPushButton::clicked,this,[this]{importFolder();});connect(clear,&QPushButton::clicked,this,[this]{QSignalBlocker b(search);search->clear();filter->setValue(0);refresh();});
  return canvas;
 }
 QWidget* buildStrip(){
  auto w=new QWidget;auto l=theme::column(w,{0,0,0,8},4);auto bar=theme::row(8);bar->setContentsMargins(8,2,2,0);
  countLabel=new QLabel;countLabel->setStyleSheet("font-size:12px;");status=new StatusText;bar->addWidget(countLabel);bar->addSpacing(6);bar->addWidget(status,1);
  cellSize=new ResetSlider(Qt::Horizontal);cellSize->setRange(120,360);cellSize->setDefaultValue(210);cellSize->setFixedWidth(110);cellSize->setToolTip("Thumbnail size");cellSize->setAccessibleName("Thumbnail size");cellSize->hide();bar->addWidget(cellSize);
  bar->addWidget(theme::label("Filter"));filter=new StarRating("Show only photos with at least this rating");filter->changed=[this](int){refresh();};bar->addWidget(filter);
  search=new SearchField;search->setAccessibleName("Search filenames");search->setFixedWidth(170);bar->addWidget(search);
  layoutSwitch=new Segments;auto strip=theme::tool(theme::Glyph::Strip,"Photo and filmstrip (G)",true),grid=theme::tool(theme::Glyph::Grid,"Photo grid (G)",true);layoutSwitch->add(strip);layoutSwitch->add(grid);strip->setChecked(true);bar->addWidget(layoutSwitch);
  l->addLayout(bar);browser=new film::List;l->addWidget(browser,1);
  connect(cellSize,&QSlider::valueChanged,this,[this](int v){browser->setCell(v);});connect(layoutSwitch->group,&QButtonGroup::idClicked,this,[this](int i){setGrid(i==1);});
  connect(search,&QLineEdit::textChanged,this,[this]{refresh();});connect(browser,&QListWidget::currentItemChanged,this,[this]{select();});connect(browser,&QListWidget::itemSelectionChanged,this,[this]{updateSelection();});connect(browser,&QListWidget::itemDoubleClicked,this,[this]{if(gridMode)setGrid(false);});
  return w;
 }
 void restoreWorkspace(){
  QSettings s("Framebath","Framebath");s.beginGroup("workspace");toolsRight->setChecked(s.value("toolsRight",false).toBool());if(!restoreGeometry(s.value("geometry").toByteArray()))resize(1500,940);
  defaultSizes();workspaceSplitter->restoreState(s.value("columns").toByteArray());verticalSplitter->restoreState(s.value("rows").toByteArray());
  const auto tone=s.value("canvas").toString();for(auto a:surrounds->actions())if(a->data().toString()==tone){a->setChecked(true);canvas->setSurround(QColor(tone));}
  cellSize->setValue(s.value("cell",210).toInt());const int scope=s.value("scope",0).toInt();s.endGroup();setScope(scope);
 }
 void storeWorkspace(){QSettings s("Framebath","Framebath");s.beginGroup("workspace");s.setValue("toolsRight",toolsRight->isChecked());s.setValue("geometry",QMainWindow::saveGeometry());s.setValue("columns",workspaceSplitter->saveState());s.setValue("rows",verticalSplitter->saveState());s.setValue("canvas",surrounds->checkedAction()->data());s.setValue("cell",cellSize->value());}

 // Quick edit: hold a key, then drag on the photo or scroll. No need to find the slider first.
 void showQuick(){auto s=quick->row->slider;const double span=s->maximum()-s->minimum();canvas->readout->set(quick->row->title(),quick->row->valueText(),(s->factoryValue()-s->minimum())/span,(s->value()-s->minimum())/span);}
 void scrub(double dx){if(!quick)return;auto s=quick->row->slider;quickRemainder+=dx*(s->maximum()-s->minimum())/900.;const int whole=int(quickRemainder);quickRemainder-=whole;if(whole)s->setValue(s->value()+whole);showQuick();}
 void endQuick(){if(!quick)return;quick=nullptr;canvas->readout->hide();}
protected:
 bool eventFilter(QObject* o,QEvent* e)override{
  if(e->type()==QEvent::WindowDeactivate&&o==this)endQuick();
  if((e->type()==QEvent::KeyPress||e->type()==QEvent::KeyRelease)&&isActiveWindow()&&!QApplication::activeModalWidget()&&!QApplication::activePopupWidget()&&!qobject_cast<QLineEdit*>(QApplication::focusWidget())){
   auto k=static_cast<QKeyEvent*>(e);
   if(e->type()==QEvent::KeyRelease){if(quick&&k->key()==quick->key){if(!k->isAutoRepeat())endQuick();return true;}}
   else if(k->modifiers()==Qt::NoModifier){
    if(quick)return true;
    if(cropMode&&(k->key()==Qt::Key_Escape||(k->key()==Qt::Key_Return&&!qobject_cast<QAbstractButton*>(QApplication::focusWidget())))){openTool(Adjust);return true;}
    if(!active.isEmpty()&&!cropMode&&!gridMode)for(const auto& q:quickEdits)if(q.key==k->key()){quick=&q;quickRemainder=0;showQuick();canvas->readout->show();canvas->readout->raise();return true;}
   }
  }
  return QMainWindow::eventFilter(o,e);
 }
 void dragEnterEvent(QDragEnterEvent* e)override{if(e->mimeData()->hasUrls())e->acceptProposedAction();}
 void dropEvent(QDropEvent* e)override{QStringList paths;for(const auto& u:e->mimeData()->urls())if(u.isLocalFile())paths<<u.toLocalFile();if(!paths.isEmpty()){e->acceptProposedAction();importPaths(paths);}}
void closeEvent(QCloseEvent *e)override{if(exporting){QMessageBox::information(this,"Export running","Please wait for the export to finish before closing.");e->ignore();return;}if(!flushEdits()){QMessageBox::warning(this,"Catalog save failed","Could not save your edits. Please retry closing after resolving the catalog error.");e->ignore();return;}storeWorkspace();QMainWindow::closeEvent(e);}
public:
 Window(QString catalog){
  db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(catalog);if(!db.open())throw std::runtime_error(db.lastError().text().toStdString());query("CREATE TABLE IF NOT EXISTS photos(path TEXT PRIMARY KEY, exposure INTEGER NOT NULL DEFAULT 0, saturation INTEGER NOT NULL DEFAULT 0)");
 {QSqlQuery columns(db);if(!columns.exec("PRAGMA table_info(photos)"))throw std::runtime_error(columns.lastError().text().toStdString());bool found=false;while(columns.next())if(columns.value(1).toString()=="rating")found=true;columns.finish();if(!found)query("ALTER TABLE photos ADD COLUMN rating INTEGER NOT NULL DEFAULT 0");}{QSqlQuery q(db);if(!q.exec("PRAGMA table_info(photos)"))throw std::runtime_error("Cannot inspect catalog");bool found=false;while(q.next())if(q.value(1).toString()=="tone")found=true;q.finish();if(!found)query("ALTER TABLE photos ADD COLUMN tone TEXT NOT NULL DEFAULT ''");}{QSqlQuery q(db);if(!q.exec("PRAGMA table_info(photos)"))throw std::runtime_error("Cannot inspect catalog");bool found=false;while(q.next())if(q.value(1).toString()=="color")found=true;q.finish();if(!found)query("ALTER TABLE photos ADD COLUMN color TEXT NOT NULL DEFAULT ''");}{QSqlQuery q(db);q.exec("PRAGMA table_info(photos)");bool found=false;while(q.next())if(q.value(1).toString()=="creative")found=true;q.finish();if(!found)query("ALTER TABLE photos ADD COLUMN creative TEXT NOT NULL DEFAULT ''");}{QSqlQuery q(db);if(!q.exec("PRAGMA table_info(photos)"))throw std::runtime_error("Cannot inspect catalog");bool found=false;while(q.next())if(q.value(1).toString()=="geometry")found=true;q.finish();if(!found)query("ALTER TABLE photos ADD COLUMN geometry TEXT NOT NULL DEFAULT ''");}workflow::init(db);cacheDir=QFileInfo(catalog).absoluteFilePath()+".previews";if(!QDir().mkpath(cacheDir))throw std::runtime_error("Cannot create thumbnail cache");
  setWindowTitle("Framebath");setMinimumSize(1040,660);setAcceptDrops(true);
  auto root=new QWidget;root->setObjectName("chrome");auto layout=theme::column(root);
  header=buildHeader();dock=buildDock();buildCanvas();filmPanel=buildStrip();
  verticalSplitter=new QSplitter(Qt::Vertical);verticalSplitter->setObjectName("verticalSplitter");verticalSplitter->setHandleWidth(6);verticalSplitter->setChildrenCollapsible(false);verticalSplitter->addWidget(canvas);verticalSplitter->addWidget(filmPanel);verticalSplitter->setStretchFactor(0,1);verticalSplitter->setStretchFactor(1,0);verticalSplitter->setContentsMargins(4,0,8,0);
  workspaceSplitter=new QSplitter(Qt::Horizontal);workspaceSplitter->setObjectName("workspaceSplitter");workspaceSplitter->setHandleWidth(4);workspaceSplitter->setChildrenCollapsible(false);workspaceSplitter->addWidget(dock);workspaceSplitter->addWidget(verticalSplitter);workspaceSplitter->setStretchFactor(0,0);workspaceSplitter->setStretchFactor(1,1);
  layout->addWidget(header);layout->addWidget(workspaceSplitter,1);setCentralWidget(root);
  buildMenus();dock->setMinimumWidth(348);dock->setMaximumWidth(520);
  auto single=[this](QTimer& t,int ms,auto fn){t.setSingleShot(true);t.setInterval(ms);connect(&t,&QTimer::timeout,this,fn);};
  single(editTimer,25,[this]{processTone();});single(settleTimer,180,[this]{draft=false;processTone();});single(saveTimer,250,[this]{flushEdits();});single(debounce,220,[this]{render();});single(thumbTimer,50,[this]{nextThumb();});single(stripTimer,120,[this]{if(!gridMode)browser->relayout();});single(lookTimer,120,[this]{renderLooks();});
  auto start=[this](QThread& t,QObject*& w){w=new QObject;w->moveToThread(&t);connect(&t,&QThread::finished,w,&QObject::deleteLater);t.start();};
  start(editThread,editWorker);start(displayThread,displayWorker);start(exportThread,exportWorker);start(thread,worker);
  rebuildUserLooks();restoreWorkspace();qApp->installEventFilter(this);refresh();browser->setFocus();
 }
 ~Window(){qApp->removeEventFilter(this);flushEdits();closing=true;++lookTicket;editTimer.stop();settleTimer.stop();saveTimer.stop();QMetaObject::invokeMethod(editWorker,[this]{gpu.reset();},Qt::BlockingQueuedConnection);editThread.quit();editThread.wait();displayThread.quit();displayThread.wait();exportThread.quit();exportThread.wait();debounce.stop();thumbTimer.stop();QMetaObject::invokeMethod(worker,[this]{engine.reset();},Qt::BlockingQueuedConnection);thread.quit();thread.wait();}
};
// CI exercises the actual desktop workspace with a temporary catalog, without ART or user data.
int uiSmoke(){
 QTemporaryDir tmp;if(!tmp.isValid())return 2;
 QStandardPaths::setTestModeEnabled(true);QSettings::setPath(QSettings::NativeFormat,QSettings::UserScope,tmp.path());
 qputenv("ART_CLI",tmp.filePath("missing-art").toLocal8Bit());
 auto settle=[](auto done){QElapsedTimer t;t.start();while(!done()&&t.elapsed()<8000)QCoreApplication::processEvents(QEventLoop::AllEvents,20);return done();};
 Window w(tmp.filePath("smoke.sqlite"));w.show();QCoreApplication::processEvents();
 auto* tools=w.findChild<QStackedWidget*>("toolPanels");auto* strip=w.findChild<QListWidget*>("filmstrip");auto* workspace=w.findChild<QSplitter*>("workspaceSplitter");auto* vertical=w.findChild<QSplitter*>("verticalSplitter");
 if(!tools||!strip||!workspace||!vertical||tools->count()!=6||workspace->count()!=2||vertical->count()!=2||strip->isWrapping()||strip->selectionMode()!=QAbstractItemView::ExtendedSelection){qCritical()<<"Workspace structure invalid";return 3;}
 if(!w.canvas->empty->isVisible()||w.canvas->viewer->isVisible()||w.exportButton->isEnabled())return 4;
 // Every adjustment row must drive one catalog field, in the stored order.
 if(w.toneSliders.contains(nullptr)||w.colorSliders.contains(nullptr)||w.creativeSliders.contains(nullptr)||w.colorSliders.size()!=w.colorFields().size())return 5;
 for(int i=0;i<w.colorSliders.size();++i){auto s=w.colorSliders[i];s->setValue(s->maximum()-1);if(*w.colorFields()[i]!=s->maximum()-1)return 6;}
 for(int i=0;i<9;++i){auto s=w.toneSliders[i];s->setValue(s->minimum()+1);if(*w.toneFields()[i]!=s->minimum()+1)return 7;}
 for(int i=0;i<tools->count();++i){w.openTool(i);QCoreApplication::processEvents();if(tools->currentIndex()!=i||!tools->currentWidget()->isVisible())return 8;}
 w.openTool(0);w.showTools->trigger();QCoreApplication::processEvents();if(w.adjustPanel->isVisible()||w.dock->width()>64||w.canvas->mapTo(&w,QPoint()).x()>80)return 9;
 w.rail->button(1)->click();QCoreApplication::processEvents();if(!w.adjustPanel->isVisible()||tools->currentIndex()!=1)return 10;
 for(int m=1;m<5;++m){w.setScope(m);if(!w.wave->isVisible())return 11;}w.setScope(0);if(w.wave->isVisible())return 11;

 // Two photos in the catalog; the render result is supplied directly, since CI has no RAW engine.
 QImage photo(900,600,QImage::Format_RGB32);for(int y=0;y<600;++y)for(int x=0;x<900;++x)photo.setPixel(x,y,qRgb(x*255/900,y*255/600,120));
 QStringList files;for(auto n:{"a.png","b.png"}){files<<tmp.filePath(n);photo.save(files.last());}
 w.importPaths({tmp.path()});if(strip->count()!=2||w.active!=files[0]||w.canvas->empty->isVisible())return 12;
 if(!settle([&]{return !w.busy&&!w.pending;}))return 13;
 auto supply=[&]{Result r;r.image=photo;r.baseline=photo;w.acceptRender(r,"key","key",0,0);return settle([&]{return !w.editBusy&&!w.displayBusy&&!w.viewer->referenceSize().isEmpty();});};
 if(!supply())return 14;
 w.splitButton->setChecked(true);if(!settle([&]{return w.viewer->comparing();}))return 15;w.before->setChecked(true);if(w.splitButton->isChecked()||!settle([&]{return !w.viewer->comparing();}))return 15;w.before->setChecked(false);
 w.openTool(Window::Film);if(!settle([&]{for(auto& l:w.looks)if(!l.tile->hasImage())return false;return w.looks.size()==4;}))return 16;
 // Crop: choosing a shape edits the geometry straight away; leaving the tool keeps it.
 w.openTool(Window::CropTool);if(!w.canvas->crop->isVisible()||!w.canvas->crop->hasImage())return 17;
 w.ratios->button(2)->click();if(qAbs(w.geometry.crop.width()*900-w.geometry.crop.height()*600)>1)return 18;
 w.openTool(0);if(w.canvas->crop->isVisible()||!w.viewer->isVisible()||!w.flushEdits())return 19;
 if(Geometry::fromData(workflow::read(w.db,files[0]).value("geometry").toString()).crop!=w.geometry.crop)return 20;
 w.toneSliders[0]->setValue(33);if(!w.flushEdits())return 21;w.undoEdit(false);if(w.tone.contrast==33)return 21;w.undoEdit(true);if(w.tone.contrast!=33)return 21;
 w.openTool(Window::History);if(w.historyList->count()<3)return 22;w.goToHistory(w.historyList->count()-1);if(w.tone.contrast==33||!w.geometry.identity())return 22;w.goToHistory(0);if(w.tone.contrast!=33)return 22;
 strip->selectAll();w.rate(4);for(int i=0;i<2;++i)if(strip->item(i)->data(film::Rating).toInt()!=4)return 23;if(w.exportButton->text()!="Export 2")return 23;
 w.openTool(0);w.setGrid(true);QCoreApplication::processEvents();if(w.canvas->isVisible()||!strip->isWrapping()||w.grab().isNull())return 24;w.setGrid(false);
 w.filter->setValue(5);w.refresh();if(strip->count()||!w.canvas->empty->isVisible()||!w.active.isEmpty())return 25;
 settle([&]{return !w.busy;});qInfo()<<"Desktop workspace smoke test passed";return 0;
}
int main(int argc,char **argv){QApplication app(argc,argv);app.setApplicationName("Framebath");app.setApplicationDisplayName("Framebath");app.setApplicationVersion(FRAMEBATH_VERSION);if(argc==2&&QString::fromLocal8Bit(argv[1])=="--version"){qInfo().noquote()<<app.applicationName()<<app.applicationVersion();return 0;}theme::apply(app);if(argc==2&&QString::fromLocal8Bit(argv[1])=="--ui-smoke"){try{return uiSmoke();}catch(const std::exception& e){qCritical()<<e.what();return 10;}}QString dir=framebathDataRoot();QDir().mkpath(dir);QString catalog=argc>1?QString::fromLocal8Bit(argv[1]):dir+"/catalog.sqlite";try{Window w(catalog);w.show();return app.exec();}catch(const std::exception &e){QMessageBox::critical(nullptr,"Startup failed",e.what());return 1;}}
