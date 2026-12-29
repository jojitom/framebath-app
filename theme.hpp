#pragma once
#include <QtWidgets>
#include <QIconEngine>

// Framebath's look. The chrome is strictly neutral grey: a tinted interface shifts how the eye
// judges a photograph, so the only colour on screen belongs to the photo or to a control that
// means a colour (hue, warmth, clipping).
namespace theme {
inline const QColor canvas("#121212"),chrome("#1D1D1D"),raised("#2A2A2A"),hover("#343434"),line("#2D2D2D"),
 text("#F2F2F2"),text2("#A9A9A9"),text3("#878787"),track("#3D3D3D");

inline void loadFonts(){
 for(auto file:{"Regular","Medium","SemiBold"})QFontDatabase::addApplicationFont(QString(":/assets/fonts/HankenGrotesk-%1.ttf").arg(file));
}
inline QFont font(int px,int weight=QFont::Normal){QFont f=qApp->font();f.setPixelSize(px);f.setWeight(QFont::Weight(weight));return f;}

inline void apply(QApplication& app){
 loadFonts();
 app.setStyle("Fusion");
 QPalette pal;
 pal.setColor(QPalette::Window,chrome);pal.setColor(QPalette::WindowText,text);
 pal.setColor(QPalette::Base,QColor("#171717"));pal.setColor(QPalette::AlternateBase,raised);
 pal.setColor(QPalette::Text,text);pal.setColor(QPalette::Button,raised);pal.setColor(QPalette::ButtonText,text);
 pal.setColor(QPalette::Highlight,QColor("#4A4A4A"));pal.setColor(QPalette::HighlightedText,Qt::white);
 pal.setColor(QPalette::ToolTipBase,raised);pal.setColor(QPalette::ToolTipText,text);
 pal.setColor(QPalette::PlaceholderText,text3);
 for(auto role:{QPalette::Text,QPalette::ButtonText,QPalette::WindowText})pal.setColor(QPalette::Disabled,role,QColor("#6A6A6A"));
 app.setPalette(pal);
 QFont f=app.font();
 if(QFontDatabase::families().contains("Hanken Grotesk"))f.setFamily("Hanken Grotesk");
 f.setPixelSize(13);app.setFont(f);
 app.setStyleSheet(R"QSS(
 QMainWindow, QDialog, QWidget#chrome { background:#1D1D1D; }
 QLabel { color:#F2F2F2; background:transparent; }
 QLabel[role="muted"] { color:#A9A9A9; font-size:12px; }
 QLabel[role="heading"] { font-size:20px; font-weight:600; }
 QLabel[role="name"] { color:#A9A9A9; }
 QLabel[role="name"][changed="true"] { color:#FFFFFF; font-weight:500; }
 QLabel[role="name"]:disabled { color:#6A6A6A; }
 QToolTip { background:#2A2A2A; color:#F2F2F2; border:1px solid #444444; padding:5px 7px; font-size:12px; }

 QMenuBar { background:transparent; }
 QMenuBar::item { padding:6px 10px; border-radius:6px; background:transparent; color:#A9A9A9; }
 QMenuBar::item:selected, QMenuBar::item:pressed { background:#2A2A2A; color:#FFFFFF; }
 QMenu { background:#262626; border:1px solid #3A3A3A; border-radius:9px; padding:6px; }
 QMenu::item { padding:7px 28px 7px 14px; border-radius:5px; }
 QMenu::item:selected { background:#3A3A3A; color:#FFFFFF; }
 QMenu::item:disabled { color:#6A6A6A; }
 QMenu::separator { height:1px; background:#3A3A3A; margin:5px 8px; }

 QPushButton { background:#2A2A2A; color:#F2F2F2; border:1px solid transparent; border-radius:7px; padding:0 12px; min-height:30px; }
 QPushButton:hover { background:#343434; }
 QPushButton:pressed { background:#404040; }
 QPushButton:disabled { background:#232323; color:#6A6A6A; }
 QPushButton:focus { border-color:#8A8A8A; }
 QPushButton[primary="true"], QDialogButtonBox QPushButton:default { background:#F2F2F2; color:#121212; font-weight:600; }
 QPushButton[primary="true"]:hover, QDialogButtonBox QPushButton:default:hover { background:#FFFFFF; }
 QPushButton[primary="true"]:disabled { background:#3A3A3A; color:#7A7A7A; }
 QPushButton[primary="true"]:focus { border-color:#1D1D1D; }
 QPushButton::menu-indicator { image:none; width:0; }

 QToolButton { background:transparent; color:#C8C8C8; border:1px solid transparent; border-radius:7px; padding:0 8px; min-height:28px; }
 QToolButton:hover { background:#2E2E2E; color:#FFFFFF; }
 QToolButton:pressed { background:#3A3A3A; }
 QToolButton:checked { background:#3C3C3C; color:#FFFFFF; }
 QToolButton:focus { border-color:#6E6E6E; }
 QToolButton:disabled { color:#5C5C5C; }
 QToolButton::menu-indicator { image:none; width:0; }
 QToolButton#rail { border-radius:9px; padding:5px 0 4px 0; font-size:11px; color:#A9A9A9; }
 QToolButton#rail:checked { background:#333333; color:#FFFFFF; }
 QToolButton#quiet { padding:0; min-height:22px; }

 QFrame#pill { background:#262626; border:1px solid #363636; border-radius:12px; }
 QFrame#segments { background:#171717; border-radius:8px; }
 QFrame#segments QToolButton { border-radius:6px; min-height:24px; padding:0 9px; color:#A9A9A9; }
 QFrame#segments QToolButton:checked { background:#3C3C3C; color:#FFFFFF; }
 QFrame#rule { background:#2D2D2D; border:0; }

 QDialogButtonBox { dialogbuttonbox-buttons-have-icons:0; }
 QLineEdit, QComboBox, QSpinBox { background:#171717; color:#F2F2F2; border:1px solid #333333; border-radius:7px; padding:0 9px; min-height:28px; selection-background-color:#5A5A5A; }
 QLineEdit:hover, QComboBox:hover, QSpinBox:hover { border-color:#4A4A4A; }
 QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color:#A0A0A0; }
 QComboBox:disabled, QSpinBox:disabled { color:#6A6A6A; border-color:#2A2A2A; }
 QComboBox::drop-down { border:0; width:24px; }
 QComboBox::down-arrow { image:none; width:0; }
 QComboBox QAbstractItemView { background:#262626; border:1px solid #3A3A3A; selection-background-color:#3A3A3A; color:#F2F2F2; outline:0; padding:4px; }
 QComboBox QAbstractItemView::item { min-height:28px; }
 QLineEdit#search { min-height:0; }
 QLineEdit#value { background:transparent; border:1px solid transparent; border-radius:5px; padding:0 2px 0 4px; min-height:20px; color:#C8C8C8; }
 QLineEdit#value:hover { background:#292929; }
 QLineEdit#value:focus { background:#121212; border-color:#8A8A8A; color:#FFFFFF; }
 QLineEdit#value:disabled { color:#5C5C5C; }

 QSlider { min-height:24px; background:transparent; }
 QSlider::groove:horizontal { height:3px; background:transparent; }
 QSlider::handle:horizontal { background:transparent; width:12px; margin:-9px 0; }

 QScrollArea { border:0; background:transparent; }
 QScrollArea > QWidget > QWidget#page { background:#1D1D1D; }
 QScrollBar:vertical { width:8px; background:transparent; }
 QScrollBar:horizontal { height:10px; background:transparent; }
 QScrollBar::handle { background:#3D3D3D; border-radius:3px; margin:2px; }
 QScrollBar::handle:vertical { min-height:32px; }
 QScrollBar::handle:horizontal { min-width:32px; }
 QScrollBar::handle:hover { background:#5A5A5A; }
 QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
 QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
 QSplitter::handle { background:transparent; }

 QListWidget { background:#171717; border:0; border-radius:10px; outline:0; }
 QListWidget::item { padding:7px 9px; border-radius:6px; }
 QListWidget::item:hover { background:#242424; }
 QListWidget::item:selected { background:#333333; color:#FFFFFF; }
 QListWidget#history { background:transparent; }
 )QSS");
}

// Line icons drawn on a 24-unit grid, so they stay sharp at any display scale without an SVG plugin.
enum class Glyph {Adjust,Color,Film,Crop,Proof,History,Undo,Redo,Before,Split,Clip,Plus,Grid,Strip,Reset,RotateLeft,RotateRight,Search,Keyboard,Photo,Chevron,Swap,Close};
inline void drawGlyph(QPainter& p,Glyph g,const QRectF& box,const QColor& color){
 p.save();p.setRenderHint(QPainter::Antialiasing);p.translate(box.topLeft());p.scale(box.width()/24.,box.height()/24.);
 QPen pen(color,1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);p.setBrush(Qt::NoBrush);
 auto l=[&](double a,double b,double c,double d){p.drawLine(QPointF(a,b),QPointF(c,d));};
 auto poly=[&](std::initializer_list<QPointF> pts){p.drawPolyline(QPolygonF(QList<QPointF>(pts)));};
 auto solid=[&](const QPainterPath& path){p.fillPath(path,color);};
 switch(g){
 case Glyph::Adjust:for(QPointF c:{QPointF(6.5,15.5),QPointF(12,8.5),QPointF(17.5,13.5)}){const double y=c.x(),x=c.y();l(4,y,x-2.4,y);l(x+2.4,y,20,y);p.drawEllipse(QPointF(x,y),2.4,2.4);}break;
 case Glyph::Color:p.drawEllipse(QPointF(12,8.6),4.8,4.8);p.drawEllipse(QPointF(8.6,14.6),4.8,4.8);p.drawEllipse(QPointF(15.4,14.6),4.8,4.8);break;
 case Glyph::Film:p.drawRoundedRect(QRectF(3.5,5,17,14),2.5,2.5);l(7.5,5,7.5,19);l(16.5,5,16.5,19);for(double y:{9.7,14.3}){l(3.5,y,7.5,y);l(16.5,y,20.5,y);}break;
 case Glyph::Crop:poly({{7,3},{7,17},{21,17}});poly({{3,7},{17,7},{17,21}});break;
 case Glyph::Proof:p.drawRoundedRect(QRectF(3.5,4.5,17,12),2,2);l(8.5,20,15.5,20);l(12,16.5,12,20);break;
 case Glyph::History:{QPainterPath a;a.arcMoveTo(QRectF(4.5,4.5,15,15),150);a.arcTo(QRectF(4.5,4.5,15,15),150,-300);p.drawPath(a);poly({{4.2,4.8},{5.3,8.6},{9.2,7.8}});poly({{12,8},{12,12.4},{15,14}});}break;
 case Glyph::Undo:case Glyph::Redo:{if(g==Glyph::Redo){p.translate(24,0);p.scale(-1,1);}poly({{8.5,5},{4.5,9},{8.5,13}});QPainterPath a(QPointF(4.5,9));a.lineTo(14.5,9);a.arcTo(QRectF(9.5,9,10,10),90,-180);a.lineTo(9,19);p.drawPath(a);}break;
 case Glyph::Before:p.drawRoundedRect(QRectF(4,4,16,16),3,3);poly({{14.5,8.5},{9.5,12},{14.5,15.5}});break;
 case Glyph::Split:{p.drawRoundedRect(QRectF(3.5,5,17,14),2.5,2.5);l(12,2.5,12,21.5);QPainterPath a;a.addRoundedRect(QRectF(3.5,5,8.5,14),2.5,2.5);p.setOpacity(p.opacity()*.4);solid(a);}break;
 case Glyph::Clip:{poly({{12,4.5},{20.5,19},{3.5,19},{12,4.5}});l(12,10.2,12,13.8);l(12,16.4,12,16.5);}break;
 case Glyph::Plus:l(12,5.5,12,18.5);l(5.5,12,18.5,12);break;
 case Glyph::Grid:for(double x:{4.,13.5})for(double y:{4.,13.5})p.drawRoundedRect(QRectF(x,y,6.5,6.5),1.5,1.5);break;
 case Glyph::Strip:p.drawRoundedRect(QRectF(4,4,16,9),1.8,1.8);for(double x:{4.,10.25,16.5})p.drawRoundedRect(QRectF(x,16.5,3.5,3.5),.8,.8);break;
 case Glyph::Reset:case Glyph::RotateLeft:case Glyph::RotateRight:{if(g==Glyph::RotateRight){p.translate(24,0);p.scale(-1,1);}QPainterPath a;a.arcMoveTo(QRectF(5,5.5,14,14),140);a.arcTo(QRectF(5,5.5,14,14),140,g==Glyph::Reset?290:235);p.drawPath(a);poly({{5.6,3.8},{6.4,8},{10.6,7.4}});}break;
 case Glyph::Search:p.drawEllipse(QPointF(10.8,10.8),5.6,5.6);l(15,15,19.5,19.5);break;
 case Glyph::Keyboard:p.drawRoundedRect(QRectF(3,6,18,12),2.4,2.4);for(double x:{7.,10.4,13.8,17.})l(x,10,x,10.05);l(8,14.3,16,14.3);break;
 case Glyph::Photo:p.drawRoundedRect(QRectF(3.5,4.5,17,15),2.5,2.5);p.drawEllipse(QPointF(8.6,9.4),1.5,1.5);poly({{4,17},{9.2,12.6},{12.6,15.6},{16,11.6},{20.3,15.8}});break;
 case Glyph::Chevron:poly({{8.5,10.2},{12,13.8},{15.5,10.2}});break;
 case Glyph::Swap:p.drawRoundedRect(QRectF(3.5,9.5,12,9),1.6,1.6);poly({{12.5,4.5},{18.8,4.5},{18.8,10.5}});poly({{16.4,8.4},{18.8,10.8},{21.2,8.4}});break;
 case Glyph::Close:l(7,7,17,17);l(17,7,7,17);break;
 }
 p.restore();
}
class GlyphEngine final:public QIconEngine {
 Glyph glyph;
public:
 explicit GlyphEngine(Glyph g):glyph(g){}
 void paint(QPainter* p,const QRect& r,QIcon::Mode mode,QIcon::State state)override{
  QColor c=mode==QIcon::Disabled?QColor("#5C5C5C"):state==QIcon::On||mode==QIcon::Active?QColor(Qt::white):QColor("#C0C0C0");
  double s=qMin(r.width(),r.height());drawGlyph(*p,glyph,QRectF(r.center().x()+.5-s/2,r.center().y()+.5-s/2,s,s),c);
 }
 QPixmap pixmap(const QSize& size,QIcon::Mode mode,QIcon::State state)override{QPixmap out(size);out.fill(Qt::transparent);QPainter p(&out);paint(&p,QRect(QPoint(),size),mode,state);return out;}
 QIconEngine* clone()const override{return new GlyphEngine(glyph);}
};
inline QIcon icon(Glyph g){return QIcon(new GlyphEngine(g));}

// The Framebath mark on a 24-unit grid: frames in perspective, fading out behind the front one.
inline QPixmap logoMark(int size,double ratio){
 QPixmap out(QSizeF(size*ratio,size*ratio).toSize());out.setDevicePixelRatio(ratio);out.fill(Qt::transparent);
 auto frame=[](double inset){ // a square with continuous corners, inset inside the unit square
  const double a=inset,b=1-inset,e=.256-inset*.96,c=e*.3;QPainterPath p(QPointF(a+e,a));
  p.lineTo(b-e,a);p.cubicTo(b-c,a,b,a+c,b,a+e);p.lineTo(b,b-e);p.cubicTo(b,b-c,b-c,b,b-e,b);
  p.lineTo(a+e,b);p.cubicTo(a+c,b,a,b-c,a,b-e);p.lineTo(a,a+e);p.cubicTo(a,a+c,a+c,a,a+e,a);p.closeSubpath();return p;};
 struct Frame {QList<QPointF> corners;double rim,strength;};
 const Frame frames[]={ // back to front: each step is thinner and fainter
  {{{.04,2.03},{13.68,.75},{13.58,15.03},{.65,17.8}},.03,.08},
  {{{2.37,2.69},{16.42,1.29},{16.18,16.19},{2.88,19.24}},.04,.22},
  {{{5.27,3.52},{19.79,1.94},{19.36,17.62},{5.65,21.02}},.05,.5},
  {{{8.93,4.57},{23.96,2.75},{23.28,19.37},{9.1,23.25}},.07,1.}};
 QPainter p(&out);p.setRenderHint(QPainter::Antialiasing);p.scale(size/24.,size/24.);
 for(const auto& [corners,rim,strength]:frames){
  QTransform t;if(!QTransform::squareToQuad(QPolygonF(corners),t))continue;
  const QPainterPath outer=t.map(frame(0)),inner=t.map(frame(rim));
  p.setCompositionMode(QPainter::CompositionMode_Clear);p.setPen(QPen(Qt::black,.9));p.setBrush(Qt::black);p.drawPath(outer); // keeps a gap around the frame in front
  p.setCompositionMode(QPainter::CompositionMode_SourceOver);p.fillPath(outer.subtracted(inner),QColor::fromRgbF(1,1,1,strength));
 }
 return out;
}

inline QLabel* label(const QString& value,const char* role="muted"){auto l=new QLabel(value);l->setProperty("role",role);return l;}
inline QVBoxLayout* column(QWidget* host,QMargins margins={},int spacing=0){auto l=new QVBoxLayout(host);l->setContentsMargins(margins);l->setSpacing(spacing);return l;}
inline QHBoxLayout* row(int spacing=8){auto l=new QHBoxLayout;l->setContentsMargins(0,0,0,0);l->setSpacing(spacing);return l;}
inline QFrame* rule(bool vertical=false){auto f=new QFrame;f->setObjectName("rule");if(vertical)f->setFixedSize(1,18);else f->setFixedHeight(1);return f;}
inline QPushButton* button(const QString& value,bool primary=false){auto b=new QPushButton(value);if(primary)b->setProperty("primary",true);b->setCursor(Qt::ArrowCursor);return b;}
inline QToolButton* tool(Glyph g,const QString& tip,bool checkable=false){
 auto b=new QToolButton;b->setIcon(icon(g));b->setIconSize({18,18});b->setToolTip(tip);b->setAccessibleName(tip.section(" (",0,0));b->setCheckable(checkable);b->setFocusPolicy(Qt::TabFocus);return b;
}
inline QToolButton* textTool(const QString& value,const QString& tip,bool checkable=false){
 auto b=new QToolButton;b->setText(value);b->setToolTip(tip);b->setCheckable(checkable);b->setFocusPolicy(Qt::TabFocus);return b;
}
}
