#pragma once
#include <QtWidgets>
#include <functional>
#include <cmath>

class PreviewViewer final:public QLabel {
 QPixmap frame,other;
 QMargins fitMargins;
 QColor surround{"#121212"};
 double split=.5;
 bool splitDrag=false;
 QSize reference;
 QPointF center{.5,.5},last;
 double manualScale=1;
 bool fitted=true,dragging=false;
 double fitScale()const{
  if(reference.isEmpty()||width()<1||height()<1)return 1;
  const auto area=fitArea();return qMin(area.width()/reference.width(),area.height()/reference.height());
 }
 double actualScale()const{return fitted?fitScale():manualScale;}
 QRectF fitArea()const{auto r=QRectF(rect()).marginsRemoved(fitMargins);return r.width()<40||r.height()<40?QRectF(rect()):r;}
 // A fitted photo rests inside the margins; once zoomed it may use the whole canvas.
 QPointF viewportCenter()const{return fitted?fitArea().center():QPointF(width()/2.,height()/2.);}
 double splitX()const{auto r=imageRect().intersected(QRectF(rect()));return r.left()+r.width()*split;}
 bool onSplit(QPointF p)const{return !other.isNull()&&std::abs(p.x()-splitX())<9;}
 void constrain(){
  if(reference.isEmpty())return;
  const auto s=actualScale();
  const double hx=width()/(2.*reference.width()*s),hy=height()/(2.*reference.height()*s);
  center.setX(hx>=.5?.5:qBound(hx,center.x(),1-hx));
  center.setY(hy>=.5?.5:qBound(hy,center.y(),1-hy));
 }
 void changed(){constrain();update();if(zoomChanged)zoomChanged();}
public:
 std::function<void()> zoomChanged;
 // While a quick-edit key is held, dragging and scrolling adjust a value instead of moving the photo.
 std::function<bool()> scrubbing;
 std::function<void(double)> scrubbed;
 void setFitMargins(QMargins m){fitMargins=m;changed();}
 void setSurround(const QColor& c){surround=c;update();}
 // Second version of the same photo, shown left of a draggable divider. A null image turns it off.
 void setComparison(const QImage& image){other=image.isNull()?QPixmap():QPixmap::fromImage(image);update();}
 bool comparing()const{return !other.isNull();}
 explicit PreviewViewer(QWidget *parent=nullptr):QLabel(parent){setAlignment(Qt::AlignCenter);setMouseTracking(true);}
 QRectF imageRect()const{
  if(reference.isEmpty())return {};
  const auto s=actualScale();QSizeF size(reference.width()*s,reference.height()*s);
  auto c=viewportCenter();
  return {QPointF(c.x()-center.x()*size.width(),c.y()-center.y()*size.height()),size};
 }
 double zoomPercent()const{return actualScale()*devicePixelRatioF()*100.;}
 QSize referenceSize()const{return reference;}
 bool isFit()const{return fitted;}
 void setFrame(const QImage& image,QSize fullSize){
  frame=QPixmap::fromImage(image);
  reference=fullSize.isEmpty()?image.size():fullSize;
  changed();
 }
 void clear(){frame=QPixmap();other=QPixmap();splitDrag=false;reference=QSize();fitted=true;center={.5,.5};dragging=false;unsetCursor();QLabel::clear();changed();}
 void fit(){fitted=true;center={.5,.5};changed();}
 void oneToOne(){if(frame.isNull())return;fitted=false;manualScale=1./devicePixelRatioF();changed();}
 void zoomAt(QPointF pos,double factor){
  if(frame.isNull()||factor<=0)return;
  auto old=imageRect();const QPointF anchor((pos.x()-old.left())/old.width(),(pos.y()-old.top())/old.height());
  const double one=1./devicePixelRatioF();
  manualScale=qBound(qMin(fitScale(),one),actualScale()*factor,qMax(fitScale(),8*one));
  fitted=false;auto offset=pos-viewportCenter();
  center={anchor.x()-offset.x()/(reference.width()*manualScale),anchor.y()-offset.y()/(reference.height()*manualScale)};
  changed();
 }
protected:
 void paintEvent(QPaintEvent *event)override{
  Q_UNUSED(event);
  QPainter p(this);p.fillRect(rect(),surround);p.setRenderHints(QPainter::SmoothPixmapTransform|QPainter::Antialiasing);
  if(frame.isNull()){p.setPen(surround.lightness()>140?QColor("#404040"):QColor("#A9A9A9"));p.drawText(rect().adjusted(40,40,-40,-40),int(Qt::AlignCenter|Qt::TextWordWrap),text());return;}
  const auto r=imageRect();p.drawPixmap(r,frame,QRectF(frame.rect()));
  if(!other.isNull()){
   const double x=splitX();p.save();p.setClipRect(QRectF(0,0,x,height()));p.drawPixmap(r,other,QRectF(other.rect()));p.restore();
   const auto shown=r.intersected(QRectF(rect()));p.setPen(QPen(QColor(0,0,0,90),3));p.drawLine(QPointF(x,shown.top()),QPointF(x,shown.bottom()));p.setPen(QPen(Qt::white,1.4));p.drawLine(QPointF(x,shown.top()),QPointF(x,shown.bottom()));
   const QPointF c(x,shown.center().y());p.setPen(Qt::NoPen);p.setBrush(Qt::white);p.drawRoundedRect(QRectF(c.x()-11,c.y()-15,22,30),11,11);
   p.setPen(QPen(QColor("#121212"),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPolyline(QPolygonF({c+QPointF(-3,-4),c+QPointF(-7,0),c+QPointF(-3,4)}));p.drawPolyline(QPolygonF({c+QPointF(3,-4),c+QPointF(7,0),c+QPointF(3,4)}));
   auto tag=[&](const QString& s,double right,double left){const double w=p.fontMetrics().horizontalAdvance(s)+18;const QRectF b(right>0?right-w:left,shown.top()+12,w,24);p.setPen(Qt::NoPen);p.setBrush(QColor(18,18,18,190));p.drawRoundedRect(b,7,7);p.setPen(Qt::white);p.drawText(b,int(Qt::AlignCenter),s);};
   if(x-shown.left()>90)tag("Before",x-12,0);if(shown.right()-x>80)tag("After",0,x+12);
  }
 }
 void resizeEvent(QResizeEvent *event)override{QLabel::resizeEvent(event);changed();}
 void wheelEvent(QWheelEvent *event)override{
  if(frame.isNull()){event->ignore();return;}
  const double steps=event->angleDelta().y()?event->angleDelta().y()/120.:event->pixelDelta().y()/60.;
  if(steps!=0&&scrubbing&&scrubbing()){if(scrubbed)scrubbed(steps*12);event->accept();return;}
  if(steps!=0)zoomAt(event->position(),std::pow(1.2,qBound(-8.,steps,8.)));
  event->accept();
 }
 void mousePressEvent(QMouseEvent *event)override{
  if(!frame.isNull()&&event->button()==Qt::LeftButton){last=event->position();dragging=true;splitDrag=onSplit(last);setCursor(splitDrag||(scrubbing&&scrubbing())?Qt::SizeHorCursor:Qt::ClosedHandCursor);event->accept();return;}
  QLabel::mousePressEvent(event);
 }
 void mouseMoveEvent(QMouseEvent *event)override{
  if(dragging&&splitDrag){const auto r=imageRect().intersected(QRectF(rect()));split=qBound(0.,(event->position().x()-r.left())/qMax(1.,r.width()),1.);update();event->accept();return;}
  if(dragging&&scrubbing&&scrubbing()){const double dx=event->position().x()-last.x();last=event->position();if(scrubbed)scrubbed(dx);event->accept();return;}
  if(!dragging&&!other.isNull()){if(onSplit(event->position()))setCursor(Qt::SizeHorCursor);else unsetCursor();}
  if(dragging){auto delta=event->position()-last;last=event->position();const auto size=imageRect().size();center-=QPointF(delta.x()/size.width(),delta.y()/size.height());changed();event->accept();return;}
  QLabel::mouseMoveEvent(event);
 }
 void mouseReleaseEvent(QMouseEvent *event)override{
  if(dragging&&event->button()==Qt::LeftButton){dragging=splitDrag=false;unsetCursor();event->accept();return;}
  QLabel::mouseReleaseEvent(event);
 }
 void mouseDoubleClickEvent(QMouseEvent *event)override{
  if(!frame.isNull()&&event->button()==Qt::LeftButton){dragging=false;unsetCursor();if(fitted)oneToOne();else fit();event->accept();return;}
  QLabel::mouseDoubleClickEvent(event);
 }
};
