#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
class GradeWheel:public QWidget{
 QImage disc;int hue=0,strength=0;bool dragging=false,active=false;
 static constexpr double pi=3.14159265358979323846;
 QRectF bounds()const{double d=qMax(2.,double(qMin(width(),height())-(height()<130?10:20)));return QRectF((width()-d)/2,(height()-d)/2,d,d);}
 void makeDisc(int d){
  if(disc.width()==d)return;disc=QImage(d,d,QImage::Format_ARGB32_Premultiplied);disc.fill(Qt::transparent);double r=d/2.;
  for(int y=0;y<d;++y){auto row=reinterpret_cast<QRgb*>(disc.scanLine(y));for(int x=0;x<d;++x){double dx=(x+.5-r)/r,dy=(r-y-.5)/r,s=std::hypot(dx,dy);if(s>1)continue;double h=std::atan2(dy,dx)/(2*pi);if(h<0)h+=1;
   // Neutral at the centre, coloured towards the rim, where the setting actually has an effect.
   const double k=std::pow(s,1.4);const QColor c=QColor::fromHsvF(h,.62,.84);auto mix=[&](double v){return .165*(1-k)+v*k;};const double edge=qBound(0.,(1-s)*r,1.);row[x]=qPremultiply(qRgba(qRound(255*mix(c.redF())),qRound(255*mix(c.greenF())),qRound(255*mix(c.blueF())),qRound(255*edge)));}}
 }
 void choose(QPointF pos){auto b=bounds();auto v=pos-b.center();double d=b.width()/2;double radius=std::hypot(v.x(),v.y());int s=qBound(0,qRound(radius/d*100),100),h=hue;if(radius>0.5){double a=std::atan2(-v.y(),v.x())*180/pi;if(a<0)a+=360;h=qRound(a)%360;}setValues(h,s);if(changed)changed(h,s);}
public:
 std::function<void(int,int)> changed;std::function<void()> touched;
 void setActive(bool on){if(active!=on){active=on;update();}}
 explicit GradeWheel(QWidget* parent=nullptr):QWidget(parent){setFixedHeight(154);setToolTip("Drag to choose hue and strength. Double-click to reset.");}
 void setValues(int h,int s){hue=qBound(0,h,360);strength=qBound(0,s,100);update();}
 int hueValue()const{return hue;}int strengthValue()const{return strength;}
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);auto b=bounds();makeDisc(qMax(2,qRound(b.width())));p.drawImage(b,disc);p.setBrush(Qt::NoBrush);
  if(active){p.setPen(QPen(Qt::white,1.6));p.drawEllipse(b.adjusted(-2.6,-2.6,2.6,2.6));}
  p.setPen(QPen(QColor(255,255,255,50),1));p.drawLine(b.center()-QPointF(4,0),b.center()+QPointF(4,0));p.drawLine(b.center()-QPointF(0,4),b.center()+QPointF(0,4));
  double a=hue*pi/180.,r=b.width()/2*strength/100.;QPointF pt=b.center()+QPointF(std::cos(a)*r,-std::sin(a)*r);p.setPen(QPen(QColor(0,0,0,130),1));p.setBrush(Qt::white);p.drawEllipse(pt,4.6,4.6);
 }
 void mousePressEvent(QMouseEvent* e)override{if(touched)touched();if(e->button()==Qt::LeftButton&&QLineF(bounds().center(),e->position()).length()<=bounds().width()/2+5){dragging=true;choose(e->position());}}
 void mouseMoveEvent(QMouseEvent* e)override{if(dragging&&(e->buttons()&Qt::LeftButton))choose(e->position());}
 void mouseReleaseEvent(QMouseEvent*)override{dragging=false;}
 void mouseDoubleClickEvent(QMouseEvent* e)override{if(e->button()==Qt::LeftButton){dragging=false;setValues(0,0);if(changed)changed(0,0);}}
};
