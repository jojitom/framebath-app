#pragma once
#include "controls.hpp"
#include "preview_viewer.hpp"
#include "crop_widget.hpp"

// Value read-out shown over the photo while a quick-edit key is held.
class QuickReadout final:public QWidget {
 QString name,value;double from=0,to=0;
public:
 explicit QuickReadout(QWidget* parent):QWidget(parent){setAttribute(Qt::WA_TransparentForMouseEvents);setFixedSize(280,84);hide();}
 void set(const QString& n,const QString& v,double origin,double position){name=n;value=v;from=origin;to=position;update();}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(QColor(255,255,255,28),1));p.setBrush(QColor(24,24,24,235));p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),14,14);
  p.setFont(theme::font(14,QFont::Medium));p.setPen(theme::text2);p.drawText(QRect(18,12,150,34),Qt::AlignVCenter|Qt::AlignLeft,name);
  p.setFont(theme::font(24,QFont::DemiBold));p.setPen(Qt::white);p.drawText(QRect(120,12,142,34),Qt::AlignVCenter|Qt::AlignRight,value);
  const double l=18,w=width()-36,y=62;p.setPen(Qt::NoPen);p.setBrush(theme::track);p.drawRoundedRect(QRectF(l,y-2,w,4),2,2);p.setBrush(Qt::white);p.drawRoundedRect(QRectF(QPointF(l+w*qMin(from,to),y-2),QPointF(l+w*qMax(from,to),y+2)),2,2);p.drawRoundedRect(QRectF(l+w*to-2.5,y-8,5,16),2.5,2.5);
 }
};

// The photograph and everything that floats over it.
class Canvas final:public QWidget {
 QWidget* corners;
 // Rounds the canvas by painting the chrome over its corners; the photo itself is never masked.
 class Corners final:public QWidget {public:explicit Corners(QWidget* p):QWidget(p){setAttribute(Qt::WA_TransparentForMouseEvents);}protected:void paintEvent(QPaintEvent*)override{QPainter p(this);p.setRenderHint(QPainter::Antialiasing);QPainterPath a;a.addRect(QRectF(rect()));a.addRoundedRect(QRectF(rect()),10,10);p.fillPath(a,theme::chrome);}};
 void place(){
  for(QWidget* w:std::initializer_list<QWidget*>{viewer,crop,empty,corners})w->setGeometry(rect());
  for(auto b:{pill,cropPill}){b->adjustSize();b->move((width()-b->width())/2,height()-b->height()-14);}
  readout->move((width()-readout->width())/2,24);
 }
public:
 PreviewViewer* viewer;CropWidget* crop;QWidget* empty;QLabel *emptyTitle,*emptyText;QHBoxLayout* emptyActions;
 QFrame *pill,*cropPill;QHBoxLayout *pillLayout,*cropLayout;Toast* toast;QuickReadout* readout;
 enum Mode{Photo,Crop,Empty};
 Canvas(){
  viewer=new PreviewViewer(this);viewer->setObjectName("photoCanvas");crop=new CropWidget({},QRectF(0,0,1,1),this);crop->setObjectName("cropCanvas");
  const QMargins room(28,28,28,72);viewer->setFitMargins(room);crop->setMargins(room);
  empty=new QWidget(this);empty->setObjectName("emptyCanvas");empty->setStyleSheet("QWidget#emptyCanvas{background:#121212;}");auto l=theme::column(empty,{40,0,40,30},10);l->addStretch();
  emptyTitle=theme::label("","heading");emptyText=theme::label("");for(auto x:{emptyTitle,emptyText}){x->setAlignment(Qt::AlignCenter);l->addWidget(x);}l->addSpacing(8);
  emptyActions=theme::row(8);emptyActions->addStretch();emptyActions->addStretch();l->addLayout(emptyActions);l->addStretch();
  corners=new Corners(this);
  auto bar=[this](QHBoxLayout*& layout){auto f=new QFrame(this);f->setObjectName("pill");layout=new QHBoxLayout(f);layout->setContentsMargins(6,5,6,5);layout->setSpacing(2);return f;};
  pill=bar(pillLayout);cropPill=bar(cropLayout);toast=new Toast(this);readout=new QuickReadout(this);
  setAcceptDrops(false);setMinimumSize(360,240);setMode(Empty);
 }
 void setMode(Mode m){viewer->setVisible(m==Photo);crop->setVisible(m==Crop);empty->setVisible(m==Empty);pill->setVisible(m==Photo);cropPill->setVisible(m==Crop);place();}
 void setSurround(const QColor& c){viewer->setSurround(c);crop->setSurround(c);}
 void relayout(){place();}
protected:
 void resizeEvent(QResizeEvent* e)override{QWidget::resizeEvent(e);place();}
};
