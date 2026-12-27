#pragma once
#include "theme.hpp"
#include "reset_slider.hpp"
#include <functional>
#include <cmath>

// On/off switch with the full QCheckBox behaviour (keyboard, signals, accessibility).
class Switch final:public QCheckBox {
public:
 explicit Switch(const QString& text={},QWidget* parent=nullptr):QCheckBox(text,parent){}
 QSize sizeHint()const override{return {fontMetrics().horizontalAdvance(text())+(text().isEmpty()?30:44),28};}
 QSize minimumSizeHint()const override{return {text().isEmpty()?30:80,28};}
protected:
 bool hitButton(const QPoint& p)const override{return rect().contains(p);}
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
  // Label on the left, switch on the right edge, so a column of switches lines up.
  QRectF t(width()-28,height()/2.-8,28,16);
  p.setPen(isEnabled()?isChecked()?theme::text:theme::text2:QColor("#6A6A6A"));
  if(!text().isEmpty())p.drawText(QRect(0,0,width()-36,height()),Qt::AlignVCenter|Qt::AlignLeft,fontMetrics().elidedText(text(),Qt::ElideRight,width()-36));
  p.setPen(hasFocus()?QPen(QColor("#A0A0A0"),1.2):QPen(Qt::NoPen));p.setBrush(!isEnabled()?theme::raised:isChecked()?QColor("#F2F2F2"):theme::track);p.drawRoundedRect(t.adjusted(.5,.5,-.5,-.5),8,8);
  p.setPen(Qt::NoPen);p.setBrush(isChecked()?QColor("#1D1D1D"):QColor("#B8B8B8"));p.drawEllipse(QPointF(isChecked()?t.right()-8:t.left()+8,t.center().y()),5,5);
 }
};

class Choice final:public QComboBox {
public:
 explicit Choice(const QStringList& items={},QWidget* parent=nullptr):QComboBox(parent){addItems(items);auto v=new QStyledItemDelegate(this);setItemDelegate(v);}
protected:
 void wheelEvent(QWheelEvent* e)override{e->ignore();}
 void paintEvent(QPaintEvent* e)override{QComboBox::paintEvent(e);QPainter p(this);theme::drawGlyph(p,theme::Glyph::Chevron,QRectF(width()-26,height()/2.-9,18,18),isEnabled()?theme::text2:QColor("#5C5C5C"));}
};

// Label, slider and typed value on one line. Double-click the label or the slider to reset.
class SliderRow final:public QWidget {
 QLabel* name;QLineEdit* field;int divisor;bool sign;
 QString text(int v)const{QString s=divisor==1?QString::number(v):QString::number(v/double(divisor),'f',divisor==100?2:1);return sign&&v>0?"+"+s:s;}
 void show(int v){
  field->setText(text(v));const bool changed=slider->modified();
  if(name->property("changed").toBool()!=changed){name->setProperty("changed",changed);name->style()->unpolish(name);name->style()->polish(name);}
 }
public:
 ResetSlider* slider;
 SliderRow(const QString& title,int lo,int hi,int def=0,int scale=1):divisor(scale),sign(lo<0){
  auto l=new QHBoxLayout(this);l->setContentsMargins(0,0,0,0);l->setSpacing(4);
  name=theme::label(title,"name");name->setFixedWidth(80);name->installEventFilter(this);
  slider=new ResetSlider(Qt::Horizontal);slider->setRange(lo,hi);slider->setDefaultValue(def);slider->setAccessibleName(title);
  field=new QLineEdit;field->setObjectName("value");field->setFixedWidth(46);field->setAlignment(Qt::AlignRight|Qt::AlignVCenter);field->setAccessibleName(title+" value");field->installEventFilter(this);
  l->addWidget(name);l->addWidget(slider,1);l->addWidget(field);setFixedHeight(28);show(def);
  connect(slider,&QSlider::valueChanged,this,[this](int v){show(v);});
  connect(field,&QLineEdit::editingFinished,this,[this]{bool ok=false;double v=field->text().trimmed().replace(',','.').toDouble(&ok);if(ok)slider->setValue(qRound(qBound(double(slider->minimum()),v*divisor,double(slider->maximum()))));show(slider->value());});
 }
 QString title()const{return name->text();}
 QString valueText()const{return field->text();}
 void hint(const QString& tip){name->setToolTip(tip);slider->setToolTip(tip);}
protected:
 bool eventFilter(QObject* o,QEvent* e)override{
  if(o==name&&e->type()==QEvent::MouseButtonDblClick){slider->restore();return true;}
  if(o==field&&e->type()==QEvent::KeyPress){
   const int k=static_cast<QKeyEvent*>(e)->key();
   if(k==Qt::Key_Return||k==Qt::Key_Enter){field->clearFocus();return true;}
   if(k==Qt::Key_Escape){show(slider->value());field->clearFocus();return true;}
   if(k==Qt::Key_Up||k==Qt::Key_Down){slider->triggerAction(k==Qt::Key_Up?QAbstractSlider::SliderSingleStepAdd:QAbstractSlider::SliderSingleStepSub);field->selectAll();return true;}
  }
  if(o==field&&e->type()==QEvent::FocusIn)QTimer::singleShot(0,field,&QLineEdit::selectAll);
  return QWidget::eventFilter(o,e);
 }
};

// A collapsible tool. Its reset button appears only while something in it differs from neutral.
class Section final:public QWidget {
 QToolButton* resetButton;QWidget* content;QWidget* header;QHBoxLayout* headerLayout;QString title;bool open=true;QList<ResetSlider*> sliders;
 QString key()const{return "sections/"+title;}
public:
 QVBoxLayout* body;
 std::function<void()> onReset;std::function<bool()> extraModified;
 explicit Section(const QString& name):title(name){
  auto l=theme::column(this);header=new QWidget;header->setFixedHeight(40);header->installEventFilter(this);header->setCursor(Qt::PointingHandCursor);header->setFocusPolicy(Qt::TabFocus);header->setAccessibleName(name);
  headerLayout=new QHBoxLayout(header);headerLayout->setContentsMargins(16,0,12,0);headerLayout->setSpacing(4);headerLayout->addStretch();
  resetButton=theme::tool(theme::Glyph::Reset,"Reset "+name.toLower());resetButton->setObjectName("quiet");resetButton->setIconSize({16,16});resetButton->setFixedSize(26,24);resetButton->hide();headerLayout->addWidget(resetButton);
  content=new QWidget;body=theme::column(content,{16,0,12,14},0);l->addWidget(header);l->addWidget(content);l->addWidget(theme::rule());
  connect(resetButton,&QToolButton::clicked,this,[this]{for(auto s:sliders)s->restore();if(onReset)onReset();refresh();});
  setOpen(QSettings("Framebath","Framebath").value(key(),true).toBool(),false);
 }
 void addHeader(QWidget* w){headerLayout->addWidget(w);}
 SliderRow* add(SliderRow* row,QVBoxLayout* to=nullptr){(to?to:body)->addWidget(row);sliders<<row->slider;connect(row->slider,&QSlider::valueChanged,this,[this]{refresh();});return row;}
 void refresh(){bool m=extraModified&&extraModified();for(auto s:sliders)m|=s->modified();if(resetButton->isHidden()==m)resetButton->setVisible(m);}
 void setOpen(bool on,bool store=true){open=on;content->setVisible(on);header->update();if(store)QSettings("Framebath","Framebath").setValue(key(),on);}
 bool isOpen()const{return open;}
protected:
 bool eventFilter(QObject* o,QEvent* e)override{
  if(o!=header)return QWidget::eventFilter(o,e);
  if(e->type()==QEvent::MouseButtonRelease&&header->rect().contains(static_cast<QMouseEvent*>(e)->position().toPoint())){setOpen(!open);return true;}
  if(e->type()==QEvent::KeyPress){int k=static_cast<QKeyEvent*>(e)->key();if(k==Qt::Key_Space||k==Qt::Key_Return){setOpen(!open);return true;}}
  if(e->type()==QEvent::FocusIn||e->type()==QEvent::FocusOut||e->type()==QEvent::Enter||e->type()==QEvent::Leave)header->update();
  if(e->type()==QEvent::Paint){
   QPainter p(header);p.setRenderHint(QPainter::Antialiasing);p.setFont(theme::font(13,QFont::DemiBold));p.setPen(theme::text);
   const QRect r(16,0,header->width()-90,40);p.drawText(r,Qt::AlignVCenter|Qt::AlignLeft,title);
   if(!open||header->underMouse()||header->hasFocus()){
    QPointF c(16+QFontMetrics(p.font()).horizontalAdvance(title)+13,20.5);p.translate(c);if(!open)p.rotate(-90);
    theme::drawGlyph(p,theme::Glyph::Chevron,QRectF(-8,-8,16,16),header->hasFocus()?theme::text:theme::text3);
   }
   return true;
  }
  return false;
 }
};

// Mutually exclusive choices shown side by side.
class Segments final:public QFrame {
 QHBoxLayout* l;
public:
 QButtonGroup* group;
 explicit Segments(const QStringList& names={},bool stretch=true){setObjectName("segments");l=new QHBoxLayout(this);l->setContentsMargins(2,2,2,2);l->setSpacing(1);group=new QButtonGroup(this);
  for(auto& n:names)add(theme::textTool(n,{},true),stretch);if(!names.isEmpty())group->button(0)->setChecked(true);}
 void add(QToolButton* b,bool stretch=false){b->setCheckable(true);if(stretch)b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);group->addButton(b,int(group->buttons().size()));l->addWidget(b,stretch?1:0);}
 void set(int i){if(auto b=group->button(i))b->setChecked(true);}
};

inline void drawStar(QPainter& p,QPointF c,double r,const QColor& color,bool filled){
 QPainterPath s;for(int i=0;i<10;++i){double a=-M_PI/2+i*M_PI/5,q=i%2?r*.46:r;QPointF v=c+QPointF(std::cos(a)*q,std::sin(a)*q);i?s.lineTo(v):s.moveTo(v);}s.closeSubpath();
 p.setPen(QPen(color,1.2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.setBrush(filled?QBrush(color):QBrush(Qt::NoBrush));p.drawPath(s);
}
class StarRating final:public QWidget {
 int rating=0,preview=-1;static constexpr int step=19;
 int at(QPointF p)const{return qBound(1,int((p.x()-2)/step)+1,5);}
public:
 std::function<void(int)> changed;
 explicit StarRating(const QString& tip){setFixedSize(5*step+4,26);setMouseTracking(true);setToolTip(tip);setAccessibleName(tip);}
 int value()const{return rating;}
 void setValue(int v){rating=qBound(0,v,5);update();}
protected:
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const int n=preview>=0?preview:rating;for(int i=0;i<5;++i)drawStar(p,{2+step*(i+.5),13.5},6.4,!isEnabled()?QColor("#454545"):i<n?preview>=0?QColor("#BDBDBD"):QColor(Qt::white):QColor("#6A6A6A"),i<n);}
 void mouseMoveEvent(QMouseEvent* e)override{preview=at(e->position());update();}
 void leaveEvent(QEvent*)override{preview=-1;update();}
 // Clicking the current rating clears it.
 void mousePressEvent(QMouseEvent* e)override{if(e->button()!=Qt::LeftButton)return;int v=at(e->position());preview=-1;setValue(v==rating?0:v);if(changed)changed(rating);}
};

// Single-line label that elides instead of forcing the window wider; the full text is in the tooltip.
class StatusText final:public QWidget {
 QString value;Qt::Alignment align;QFont face;QColor color;
public:
 explicit StatusText(Qt::Alignment a=Qt::AlignLeft,QFont f=theme::font(12),QColor c=theme::text2):align(a),face(f),color(c){setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);setFixedHeight(24);}
 void setText(const QString& s){value=s;setToolTip(QFontMetrics(face).horizontalAdvance(s)>width()?s:QString());update();}
 QString text()const{return value;}
protected:
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.setFont(face);p.setPen(color);p.drawText(rect(),int(Qt::AlignVCenter|align),QFontMetrics(face).elidedText(value,Qt::ElideMiddle,width()));}
};

class SearchField final:public QLineEdit {
public:
 SearchField(){setObjectName("search");setFixedHeight(30);setPlaceholderText("Search");setClearButtonEnabled(true);setTextMargins(20,0,0,0);}
protected:
 void paintEvent(QPaintEvent* e)override{QLineEdit::paintEvent(e);QPainter p(this);theme::drawGlyph(p,theme::Glyph::Search,QRectF(9,height()/2.-8.5,17,17),theme::text3);}
};

// A colour chip in the colour editor; the dot underneath marks a range that has been adjusted.
class ColorChip final:public QAbstractButton {
 QColor color;bool marked=false;
public:
 ColorChip(const QColor& c,const QString& name):color(c){setCheckable(true);setFixedSize(36,40);setToolTip(name);setAccessibleName(name);}
 void mark(bool on){if(marked!=on){marked=on;update();}}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);QPointF c(18,16);
  if(isChecked()||hasFocus()){p.setPen(QPen(isChecked()?QColor(Qt::white):theme::text3,1.8));p.setBrush(Qt::NoBrush);p.drawEllipse(c,13,13);}
  p.setPen(Qt::NoPen);p.setBrush(color);const double r=isChecked()?9:underMouse()?11:10;p.drawEllipse(c,r,r);
  if(marked){p.setBrush(Qt::white);p.drawEllipse(QPointF(18,36),1.8,1.8);}
 }
};

// A look, shown on the current photograph rather than by name alone.
class LookTile final:public QAbstractButton {
 QImage image;
public:
 LookTile(const QString& name,const QString& tip){setText(name);setToolTip(tip);setAccessibleName(name);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);setFixedHeight(116);setAttribute(Qt::WA_Hover);}
 void setImage(const QImage& im){image=im;update();}
 bool hasImage()const{return !image.isNull();}
 QSize sizeHint()const override{return {130,116};}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
  QRectF r(1,1,width()-2,height()-26);QPainterPath clip;clip.addRoundedRect(r,7,7);p.fillPath(clip,QColor("#171717"));
  if(!image.isNull()){p.save();p.setClipPath(clip);const double k=qMax(r.width()/image.width(),r.height()/image.height());QSizeF s=QSizeF(image.size())*k;p.drawImage(QRectF(r.center()-QPointF(s.width()/2,s.height()/2),s),image);p.restore();}
  if(underMouse()||hasFocus()){p.setPen(QPen(isDown()?QColor("#A0A0A0"):QColor(Qt::white),1.8));p.setBrush(Qt::NoBrush);p.drawRoundedRect(r.adjusted(.4,.4,-.4,-.4),7,7);}
  p.setFont(theme::font(12));p.setPen(underMouse()?theme::text:theme::text2);p.drawText(QRect(2,height()-22,width()-4,20),Qt::AlignVCenter|Qt::AlignLeft,p.fontMetrics().elidedText(text(),Qt::ElideRight,width()-4));
 }
};

// Short confirmation over the photograph; errors stay longer.
class Toast final:public QLabel {
 QTimer timer;
public:
 explicit Toast(QWidget* parent):QLabel(parent){setStyleSheet("background:#F2F2F2;color:#121212;border-radius:9px;padding:9px 14px;font-weight:500;");setAttribute(Qt::WA_TransparentForMouseEvents);setWordWrap(true);hide();timer.setSingleShot(true);connect(&timer,&QTimer::timeout,this,&QWidget::hide);}
 void show(const QString& s,int ms){setText(s);const int room=qMax(160,parentWidget()->width()-80);setFixedWidth(qMin(room,fontMetrics().horizontalAdvance(s)+40));setFixedHeight(heightForWidth(width()));move((parentWidget()->width()-width())/2,18);QLabel::show();raise();timer.start(ms);}
};

namespace film {
enum Role{Path=Qt::UserRole,Rating,Missing};
// Thumbnails keep their own aspect ratio; the frame around a photo is never wider than the photo.
class Delegate final:public QStyledItemDelegate {
 QListWidget* list;
public:
 bool grid=false;int cell=200;
 explicit Delegate(QListWidget* l):QStyledItemDelegate(l),list(l){}
 QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex& index)const override{
  if(grid){
   // Stretch the cells so each row fills the width exactly.
   const int room=list->maximumViewportSize().width()-list->style()->pixelMetric(QStyle::PM_ScrollBarExtent,nullptr,list->verticalScrollBar())-2,columns=qMax(1,room/cell),w=room/columns;return {w,qRound(w*.7)+30};
  }
  const int h=qMax(60,list->viewport()->height()-6),photo=h-30;auto icon=qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
  double aspect=1.5;if(!icon.isNull()){auto s=icon.actualSize({1024,1024});if(!s.isEmpty())aspect=qBound(.6,double(s.width())/s.height(),2.4);}
  return {qRound(photo*aspect)+10,h};
 }
 void paint(QPainter* p,const QStyleOptionViewItem& o,const QModelIndex& index)const override{
  p->save();p->setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
  const bool selected=o.state.testFlag(QStyle::State_Selected),hovered=o.state.testFlag(QStyle::State_MouseOver),current=list->currentIndex()==index;
  QRectF area=QRectF(o.rect).adjusted(5,5,-5,-25),r=area;auto icon=qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
  if(!icon.isNull()){
   const double dpr=p->device()->devicePixelRatioF();QPixmap pix=icon.pixmap((area.size()*dpr*2).toSize());QSizeF s=QSizeF(pix.size()).scaled(area.size(),Qt::KeepAspectRatio);
   r=QRectF(area.center()-QPointF(s.width()/2,s.height()/2),s);QPainterPath clip;clip.addRoundedRect(r,4,4);
   p->save();p->setClipPath(clip);if(!selected&&!hovered&&list->selectedItems().size()>1)p->setOpacity(.55);p->drawPixmap(r,pix,QRectF(pix.rect()));p->restore();
  }else{p->setPen(Qt::NoPen);p->setBrush(QColor("#232323"));p->drawRoundedRect(r,4,4);theme::drawGlyph(*p,theme::Glyph::Photo,QRectF(r.center()-QPointF(11,11),QSizeF(22,22)),QColor("#5C5C5C"));}
  if(selected||hovered){p->setPen(QPen(current?QColor(Qt::white):QColor(selected?"#C0C0C0":"#5C5C5C"),current?2.4:1.6));p->setBrush(Qt::NoBrush);p->drawRoundedRect(r.adjusted(-2.6,-2.6,2.6,2.6),6,6);}
  const int rating=index.data(Rating).toInt();QRectF foot(r.left(),o.rect.bottom()-19,r.width(),17);
  const double stars=rating*10;for(int i=0;i<rating;++i)drawStar(*p,{foot.right()-stars+i*10+5,foot.center().y()+.5},3.6,selected?QColor(Qt::white):QColor("#B0B0B0"),true);
  p->setFont(theme::font(11));p->setPen(selected?theme::text:theme::text3);QString name=index.data(Qt::DisplayRole).toString();if(index.data(Missing).toBool())name="Missing · "+name;
  const double room=foot.width()-(rating?stars+5:0);if(p->fontMetrics().horizontalAdvance(name)>room)name=QFileInfo(name).completeBaseName();
  if(room>24)p->drawText(QRectF(foot.left(),foot.top(),room,17),Qt::AlignVCenter|Qt::AlignLeft,p->fontMetrics().elidedText(name,Qt::ElideMiddle,int(room)));
  p->restore();
 }
};
class List final:public QListWidget {
public:
 Delegate* cards;
 List():cards(new Delegate(this)){
  setObjectName("filmstrip");setAccessibleName("Catalog");setItemDelegate(cards);setViewMode(IconMode);setMovement(Static);setResizeMode(Adjust);setSpacing(0);setUniformItemSizes(false);
  setSelectionMode(ExtendedSelection);setSelectionRectVisible(true);setMouseTracking(true);setHorizontalScrollMode(ScrollPerPixel);setVerticalScrollMode(ScrollPerPixel);setMinimumHeight(96);setViewportMargins(5,4,5,2);setGrid(false);
 }
 void setGrid(bool on){
  cards->grid=on;setFlow(LeftToRight);setWrapping(on);setHorizontalScrollBarPolicy(on?Qt::ScrollBarAlwaysOff:Qt::ScrollBarAsNeeded);setVerticalScrollBarPolicy(on?Qt::ScrollBarAsNeeded:Qt::ScrollBarAlwaysOff);
  relayout();QTimer::singleShot(0,this,[this]{if(currentItem())scrollToItem(currentItem(),PositionAtCenter);});
 }
 void setCell(int px){cards->cell=px;relayout();}
 void relayout(){doItemsLayout();viewport()->update();}
protected:
 void resizeEvent(QResizeEvent* e)override{QListWidget::resizeEvent(e);if(cards->grid||e->size().height()!=e->oldSize().height())relayout();}
};
}
