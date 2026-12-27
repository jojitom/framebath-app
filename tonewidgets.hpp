#pragma once
#include <QtWidgets>
#include <functional>
#include "tone.hpp"
class CurveWidget:public QWidget {
 std::array<std::array<int,256>,3> backdrop{};
public:
 void setBackdrop(const std::array<std::array<int,256>,3>& b){backdrop=b;update();}
 Tone* tone;int channel=0,drag=-1;std::function<void()> changed;
 explicit CurveWidget(Tone* t):tone(t){setMinimumHeight(190);setMouseTracking(true);setToolTip("Click to add a point; drag horizontally or vertically; right-click an interior point to remove it.");}
 QRectF area()const{return QRectF(rect()).adjusted(12,12,-12,-12);}
 QPointF screen(Tone::Point p)const{auto a=area();return {a.left()+a.width()*p[0]/255.,a.bottom()-a.height()*p[1]/255.};}
 Tone::Point value(QPointF p)const{auto a=area();return {qBound(0,qRound((p.x()-a.left())/a.width()*255),255),qBound(0,qRound((a.bottom()-p.y())/a.height()*255),255)};}
 int hit(QPointF p)const{auto points=tone->points(channel);int best=-1;double distance=9;for(int i=0;i<int(points.size());++i){double d=QLineF(p,screen(points[i])).length();if(d<distance){distance=d;best=i;}}return best;}
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);p.setBrush(QColor("#141414"));p.drawRoundedRect(QRectF(rect()),9,9);auto a=area();
  // The photo's own distribution sits behind the curve, so it is clear which tones a point will move.
  int peak=1;for(auto& b:backdrop)for(int i=2;i<254;++i)peak=std::max(peak,b[i]);
  if(peak>1){p.setBrush(QColor("#242424"));for(int c=0;c<3;++c){if(channel&&c!=channel-1)continue;QPainterPath h(a.bottomLeft());for(int i=0;i<256;++i)h.lineTo(a.left()+a.width()*i/255.,a.bottom()-std::min(1.,std::sqrt(double(backdrop[c][i])/peak))*a.height()*.8);h.lineTo(a.bottomRight());p.drawPath(h);}}
  p.setBrush(Qt::NoBrush);p.setPen(QColor(255,255,255,20));
  for(int i=0;i<=4;++i){double x=a.left()+a.width()*i/4,y=a.top()+a.height()*i/4;p.drawLine(QPointF(x,a.top()),QPointF(x,a.bottom()));p.drawLine(QPointF(a.left(),y),QPointF(a.right(),y));}
  p.setPen(QPen(QColor(255,255,255,45),1));p.drawLine(a.bottomLeft(),a.topRight());
  QColor colors[]={Qt::white,QColor("#e77878"),QColor("#76cb89"),QColor("#80aaff")};p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(colors[channel],2));QPainterPath path;
  for(int i=0;i<=256;++i){double x=i/256.;QPointF pos(a.left()+a.width()*x,a.bottom()-a.height()*tone->curve(channel,x));if(i==0)path.moveTo(pos);else path.lineTo(pos);}p.drawPath(path);
  auto points=tone->points(channel);for(int i=0;i<int(points.size());++i){p.setBrush(i==drag?colors[channel]:QColor("#141414"));p.drawEllipse(screen(points[i]),4,4);}
 }
 void notify(){update();if(changed)changed();}
 void mousePressEvent(QMouseEvent* e)override{
  auto points=tone->points(channel);int at=hit(e->position());
  if(e->button()==Qt::RightButton){if(at>0&&at<int(points.size())-1){points.erase(points.begin()+at);tone->custom[channel]=std::move(points);drag=-1;notify();}return;}
  if(e->button()!=Qt::LeftButton||!area().adjusted(-5,-5,5,5).contains(e->position()))return;
  if(at>=0){drag=at;update();return;}
  if(points.size()>=Tone::maxPoints)return;
  auto v=value(e->position());if(v[0]==0||v[0]==255)return;
  auto it=std::lower_bound(points.begin(),points.end(),v[0],[](auto p,int x){return p[0]<x;});
  if(it!=points.end()&&(*it)[0]==v[0]){drag=int(it-points.begin());return;}
  drag=int(it-points.begin());points.insert(it,v);tone->custom[channel]=std::move(points);notify();
 }
 void mouseMoveEvent(QMouseEvent* e)override{
  if(drag<0||!(e->buttons()&Qt::LeftButton))return;
  auto points=tone->points(channel);if(drag>=int(points.size())){drag=-1;return;}
  auto v=value(e->position());if(drag==0)v[0]=0;else if(drag==int(points.size())-1)v[0]=255;else v[0]=qBound(points[drag-1][0]+1,v[0],points[drag+1][0]-1);
  if(points[drag]==v)return;points[drag]=v;tone->custom[channel]=std::move(points);notify();
 }
 void mouseReleaseEvent(QMouseEvent*)override{drag=-1;update();}
 void setChannel(int c){channel=qBound(0,c,3);drag=-1;update();}
};
using HistogramBins=std::array<std::array<int,256>,3>;
// Filled curve through one channel. The end bins are left out of the scale: they hold clipped pixels
// and would otherwise flatten everything else.
inline QPainterPath histogramPath(const std::array<int,256>& bins,double peak,const QRectF& r){
 QPainterPath path(r.bottomLeft());
 for(int i=0;i<256;++i){double sum=0;int n=0;for(int k=-1;k<=1;++k)if(i+k>=0&&i+k<256){sum+=bins[i+k];++n;}path.lineTo(r.left()+r.width()*i/255.,r.bottom()-std::min(1.,std::sqrt(sum/n/peak))*r.height());}
 path.lineTo(r.bottomRight());path.closeSubpath();return path;
}
inline double histogramPeak(const HistogramBins& bins){int peak=1;for(auto& b:bins)for(int i=2;i<254;++i)peak=std::max(peak,b[i]);return peak;}
class Histogram:public QWidget {
 HistogramBins bins{};int total=0;bool warning=false;
 double clipped(int bin)const{int n=0;for(auto& b:bins)n=std::max(n,b[bin]);return total?double(n)/total:0;}
 QRectF corner(bool high)const{return QRectF(high?width()-24:4,4,20,20);}
public:
 std::function<void()> clipToggled;
 Histogram(){setMinimumHeight(100);setMouseTracking(true);setAccessibleName("Histogram");}
 const HistogramBins& data()const{return bins;}
 void setWarning(bool on){warning=on;update();}
 void load(const QImage &im){bins={};total=im.width()*im.height();auto rgb=im.convertToFormat(QImage::Format_RGB32);for(int y=0;y<rgb.height();++y){auto row=reinterpret_cast<const QRgb*>(rgb.constScanLine(y));for(int x=0;x<rgb.width();++x){++bins[0][qRed(row[x])];++bins[1][qGreen(row[x])];++bins[2][qBlue(row[x])];}}update();}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);QPainterPath clip;clip.addRoundedRect(QRectF(rect()),9,9);p.setClipPath(clip);p.fillRect(rect(),QColor("#141414"));
  const QRectF r=QRectF(rect()).adjusted(0,12,0,0);p.setPen(QColor("#222222"));for(int i=1;i<4;++i)p.drawLine(QPointF(width()*i/4.,0),QPointF(width()*i/4.,height()));
  if(!total)return;
  const double peak=histogramPeak(bins);const QColor colors[]={QColor(196,62,58),QColor(62,150,84),QColor(62,104,206)};
  p.setCompositionMode(QPainter::CompositionMode_Screen);p.setPen(Qt::NoPen);for(int c=0;c<3;++c){p.setBrush(colors[c]);p.drawPath(histogramPath(bins[c],peak,r));}
  p.setCompositionMode(QPainter::CompositionMode_SourceOver);
  // Shadow and highlight clipping lamps: lit when more than 0.1% of the photo is clipped.
  for(bool high:{false,true}){const auto b=corner(high);const bool lit=clipped(high?255:0)>.001;QPolygonF t=high?QPolygonF({b.topRight()+QPointF(-5,5),b.topRight()+QPointF(-14,5),b.topRight()+QPointF(-5,14)}):QPolygonF({b.topLeft()+QPointF(5,5),b.topLeft()+QPointF(14,5),b.topLeft()+QPointF(5,14)});
   p.setPen(warning?QPen(Qt::white,1):QPen(Qt::NoPen));p.setBrush(lit?high?QColor("#FF5A50"):QColor("#5E8CFF"):QColor("#3A3A3A"));p.drawPolygon(t);}
 }
 void mouseMoveEvent(QMouseEvent* e)override{const bool low=corner(false).contains(e->position()),high=corner(true).contains(e->position());setCursor(low||high?Qt::PointingHandCursor:Qt::ArrowCursor);setToolTip(low||high?QString("%1 clipped: %2%\nClick to show clipping on the photo").arg(low?"Shadows":"Highlights").arg(100*clipped(low?0:255),0,'f',1):QString());}
 void mousePressEvent(QMouseEvent* e)override{if((corner(false).contains(e->position())||corner(true).contains(e->position()))&&clipToggled)clipToggled();}
};
