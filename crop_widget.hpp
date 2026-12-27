#pragma once
#include <QtWidgets>
#include <QPainterPath>
#include <cmath>
#include <algorithm>
#include <functional>
// Crop directly on the photograph: drag a corner or edge to resize, drag inside to move,
// drag anywhere on an uncropped photo to draw a new frame.
class CropWidget final:public QWidget{
 enum Mode{None,New,Move,Resize};
 QPixmap frame;QRectF selection,start;QPointF anchor,grab;double ratio=0;Mode mode=None;int hx=0,hy=0;QMargins margins;QColor surround{"#121212"};
 QRectF area()const{auto r=QRectF(rect()).marginsRemoved(margins);return r.width()<60||r.height()<60?QRectF(rect()):r;}
 QRectF imageRect()const{
  const auto a=area();const QSizeF size=QSizeF(frame.size()).scaled(a.size(),Qt::KeepAspectRatio);
  return QRectF(a.center()-QPointF(size.width()/2,size.height()/2),size);
 }
 QRectF selectionRect()const{auto r=imageRect();return {r.x()+selection.x()*r.width(),r.y()+selection.y()*r.height(),selection.width()*r.width(),selection.height()*r.height()};}
 QPointF normalized(QPointF p)const{auto r=imageRect();return {std::clamp((p.x()-r.x())/r.width(),0.,1.),std::clamp((p.y()-r.y())/r.height(),0.,1.)};}
 bool full()const{return selection.width()>.999&&selection.height()>.999;}
 double unitRatio()const{return ratio*frame.height()/std::max(1,frame.width());}
 // Which side of the frame a point grabs, as -1/0/1 per axis; both 0 means none.
 std::pair<int,int> handleAt(QPointF p)const{
  const auto c=selectionRect();const double t=12;if(!c.adjusted(-t,-t,t,t).contains(p))return {0,0};
  int x=std::abs(p.x()-c.left())<t?-1:std::abs(p.x()-c.right())<t?1:0,y=std::abs(p.y()-c.top())<t?-1:std::abs(p.y()-c.bottom())<t?1:0;
  // Corners are easier to hit than their exact point: the whole bracket counts.
  const double k=std::min({26.,c.width()/3,c.height()/3});if(y&&!x)x=p.x()<c.left()+k?-1:p.x()>c.right()-k?1:0;else if(x&&!y)y=p.y()<c.top()+k?-1:p.y()>c.bottom()-k?1:0;return {x,y};
 }
 void dragTo(QPointF point){
  auto d=normalized(point)-anchor;
  if(ratio>0){
   const double r=unitRatio();
   const double signX=d.x()<0?-1:1,signY=d.y()<0?-1:1;
   double w=std::max(std::abs(d.x()),std::abs(d.y())*r);
   w=std::min({w,signX<0?anchor.x():1-anchor.x(),r*(signY<0?anchor.y():1-anchor.y())});
   d=QPointF(signX*w,signY*w/r);
  }
  auto next=QRectF(anchor,anchor+d).normalized();
  if(next.width()>=.001&&next.height()>=.001)selection=next;
  update();
 }
 void dragEdge(QPointF point){
  const auto n=normalized(point);auto s=start;constexpr double least=.02;
  if(hx<0)s.setLeft(std::min(n.x(),s.right()-least));if(hx>0)s.setRight(std::max(n.x(),s.left()+least));
  if(hy<0)s.setTop(std::min(n.y(),s.bottom()-least));if(hy>0)s.setBottom(std::max(n.y(),s.top()+least));
  if(ratio>0){
   // Keep the shape: the other axis follows around the frame's centre line.
   const double r=unitRatio();if(hx){double h=s.width()/r;const double room=2*std::min(start.center().y(),1-start.center().y());if(h>room){h=room;const double w=h*r;if(hx<0)s.setLeft(s.right()-w);else s.setRight(s.left()+w);}s.setTop(start.center().y()-h/2);s.setHeight(h);}
   else{double w=s.height()*r;const double room=2*std::min(start.center().x(),1-start.center().x());if(w>room){w=room;const double h=w/r;if(hy<0)s.setTop(s.bottom()-h);else s.setBottom(s.top()+h);}s.setLeft(start.center().x()-w/2);s.setWidth(w);}
  }
  selection=s;update();
 }
 void updateCursor(QPointF p){
  auto [x,y]=handleAt(p);if(x&&y)setCursor(x==y?Qt::SizeFDiagCursor:Qt::SizeBDiagCursor);else if(x)setCursor(Qt::SizeHorCursor);else if(y)setCursor(Qt::SizeVerCursor);else setCursor(!full()&&selectionRect().contains(p)?Qt::SizeAllCursor:Qt::CrossCursor);
 }
public:
 std::function<void()> changed;
 CropWidget(const QImage& image,QRectF crop,QWidget* parent=nullptr):QWidget(parent),frame(QPixmap::fromImage(image)),selection(crop){setMouseTracking(true);setCursor(Qt::CrossCursor);setAccessibleName("Crop frame");}
 void setImage(const QImage& image){frame=QPixmap::fromImage(image);update();}
 void setCrop(QRectF crop){if(mode==None){selection=crop;update();}}
 void setMargins(QMargins m){margins=m;update();}
 void setSurround(const QColor& c){surround=c;update();}
 bool hasImage()const{return !frame.isNull();}
 QRectF crop()const{return selection;}
 void setRatio(double value){ratio=value;
  if(ratio>0&&!frame.isNull()){const double r=unitRatio();double w=std::min(1.,r),h=w/r;selection=QRectF((1-w)/2,(1-h)/2,w,h);}
  update();
 }
 void reset(){selection=QRectF(0,0,1,1);ratio=0;update();}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.fillRect(rect(),surround);if(frame.isNull()){p.setPen(QColor("#A9A9A9"));p.drawText(rect(),Qt::AlignCenter,"Loading preview…");return;}
  auto r=imageRect();p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawPixmap(r,frame,QRectF(frame.rect()));
  const auto c=selectionRect();
  QPainterPath dim;dim.addRect(r);dim.addRect(c);dim.setFillRule(Qt::OddEvenFill);p.fillPath(dim,QColor(0,0,0,165));
  p.setPen(QPen(QColor(255,255,255,mode==None?70:140),1));for(int i=1;i<3;++i){double x=c.left()+c.width()*i/3,y=c.top()+c.height()*i/3;p.drawLine(QPointF(x,c.top()),QPointF(x,c.bottom()));p.drawLine(QPointF(c.left(),y),QPointF(c.right(),y));}
  p.setPen(QPen(QColor(255,255,255,190),1));p.setBrush(Qt::NoBrush);p.drawRect(c);
  // Corner brackets and edge grips sit just outside the frame so they never cover the picture.
  p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(Qt::white,3.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));const double k=std::min({20.,c.width()/3,c.height()/3});const auto o=c.adjusted(-1.7,-1.7,1.7,1.7);
  for(int x:{-1,1})for(int y:{-1,1}){QPointF q(x<0?o.left():o.right(),y<0?o.top():o.bottom());p.drawPolyline(QPolygonF({q-QPointF(x*k,0),q,q-QPointF(0,y*k)}));}
  if(c.width()>90)for(double y:{o.top(),o.bottom()})p.drawLine(QPointF(c.center().x()-9,y),QPointF(c.center().x()+9,y));
  if(c.height()>90)for(double x:{o.left(),o.right()})p.drawLine(QPointF(x,c.center().y()-9),QPointF(x,c.center().y()+9));
 }
 void mousePressEvent(QMouseEvent *e)override{
  if(e->button()!=Qt::LeftButton||frame.isNull())return;
  start=selection;auto [x,y]=handleAt(e->position());hx=x;hy=y;
  if(x&&y){mode=New;anchor=QPointF(x<0?selection.right():selection.left(),y<0?selection.bottom():selection.top());}
  else if(x||y)mode=Resize;
  else if(!full()&&selectionRect().contains(e->position())){mode=Move;grab=normalized(e->position());}
  else if(imageRect().contains(e->position())){anchor=normalized(e->position());mode=New;}
  else return;
  e->accept();update();
 }
 void mouseMoveEvent(QMouseEvent *e)override{
  if(mode==New)dragTo(e->position());else if(mode==Resize)dragEdge(e->position());
  else if(mode==Move){auto r=imageRect();QPointF d((e->position().x()-r.x())/r.width()-grab.x(),(e->position().y()-r.y())/r.height()-grab.y());selection.moveTo(std::clamp(start.x()+d.x(),0.,1-start.width()),std::clamp(start.y()+d.y(),0.,1-start.height()));update();}
  else updateCursor(e->position());
 }
 void mouseReleaseEvent(QMouseEvent *e)override{
  if(mode==None||e->button()!=Qt::LeftButton)return;if(mode==New)dragTo(e->position());
  // A plain click is not a crop.
  if(selection.width()<.02||selection.height()<.02)selection=start;
  mode=None;updateCursor(e->position());update();if(selection!=start&&changed)changed();
 }
};
