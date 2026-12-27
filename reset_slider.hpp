#pragma once
#include <QSlider>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QStyleOptionSlider>
#include <QPainter>
#include <QLinearGradient>

// The one slider used for every adjustment. The fill grows from the default value rather than from
// the left edge, so any deviation from neutral is visible at a glance.
// Wheel events bubble to the enclosing scroll area. Keyboard and dragging remain intact.
class ResetSlider final : public QSlider {
 int defaultValue=0;
 bool resetRelease=false;
 QGradientStops stops;
 QRect handleRect()const{QStyleOptionSlider option;initStyleOption(&option);return style()->subControlRect(QStyle::CC_Slider,&option,QStyle::SC_SliderHandle,this);}
 double xFor(int v)const{const int w=handleRect().width();return w/2.+QStyle::sliderPositionFromValue(minimum(),maximum(),v,width()-w,invertedAppearance());}
public:
 explicit ResetSlider(Qt::Orientation orientation):QSlider(orientation){}
 void setDefaultValue(int value){defaultValue=value;setValue(value);update();}
 int factoryValue()const{return defaultValue;}
 bool modified()const{return value()!=defaultValue;}
 void restore(){setValue(defaultValue);}
 // Colour the track when the control itself means a colour (warmth, tint, hue...).
 void setTrack(const QGradientStops& s){stops=s;update();}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
  const double y=height()/2.,x=xFor(sliderPosition()),origin=xFor(defaultValue),left=6,right=width()-6;
  const bool on=isEnabled(),tinted=!stops.isEmpty()&&on;
  if(tinted){QLinearGradient g(left,0,right,0);g.setStops(stops);p.setBrush(g);}else p.setBrush(QColor(on?"#3D3D3D":"#2A2A2A"));
  p.drawRoundedRect(QRectF(left,y-1.5,right-left,3),1.5,1.5);
  if(on){
   if(!tinted){p.setBrush(QColor("#D8D8D8"));p.drawRoundedRect(QRectF(QPointF(qMin(origin,x),y-1.5),QPointF(qMax(origin,x),y+1.5)),1.5,1.5);}
   if(defaultValue!=minimum()&&defaultValue!=maximum()){p.setBrush(QColor("#787878"));p.drawRect(QRectF(origin-.5,y+4.5,1,3));}
  }
  const double w=isSliderDown()?5:4,h=isSliderDown()||underMouse()?17:15;
  p.setBrush(palette().color(QPalette::Window));p.drawRoundedRect(QRectF(x-w/2-2.5,y-h/2-1,w+5,h+2),4,4);
  if(hasFocus()&&!isSliderDown()){p.setBrush(QColor("#6A6A6A"));p.drawRoundedRect(QRectF(x-w/2-1.5,y-h/2-1.5,w+3,h+3),3.5,3.5);}
  p.setBrush(QColor(on?"#FFFFFF":"#5C5C5C"));p.drawRoundedRect(QRectF(x-w/2,y-h/2,w,h),w/2,w/2);
 }
 void enterEvent(QEnterEvent* e)override{QSlider::enterEvent(e);update();}
 void leaveEvent(QEvent* e)override{QSlider::leaveEvent(e);update();}
 void wheelEvent(QWheelEvent *event) override {event->ignore();}
 void mousePressEvent(QMouseEvent *event) override {
  resetRelease=false;
  // Clicking the track jumps there and keeps dragging, instead of stepping by a page.
  if(event->button()==Qt::LeftButton){const auto h=handleRect();const int x=event->position().toPoint().x();
   if(!h.adjusted(-2,-20,2,20).contains(event->position().toPoint()))setValue(QStyle::sliderValueFromPosition(minimum(),maximum(),x-h.width()/2,width()-h.width()));
  }
  // Hand the base class a point on the handle's own row so a press anywhere in the row starts a drag.
  const auto h=handleRect();QPointF at(qBound(double(h.left()+1),event->position().x(),double(h.right()-1)),h.center().y());
  QMouseEvent press(event->type(),at,event->globalPosition(),event->button(),event->buttons(),event->modifiers());QSlider::mousePressEvent(&press);event->accept();
 }
 void mouseDoubleClickEvent(QMouseEvent *event) override {
  if(event->button()==Qt::LeftButton){setSliderDown(false);restore();resetRelease=true;event->accept();return;}
  QSlider::mouseDoubleClickEvent(event);
 }
 void mouseReleaseEvent(QMouseEvent *event) override {
  if(resetRelease && event->button()==Qt::LeftButton){resetRelease=false;event->accept();return;}
  QSlider::mouseReleaseEvent(event);update();
 }
};
