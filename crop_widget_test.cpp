#include "crop_widget.hpp"
#include <QTest>
#include <cassert>
int main(int argc,char **argv){
 QApplication app(argc,argv);QImage image(400,200,QImage::Format_RGB32);image.fill(Qt::gray);
 CropWidget widget(image,QRectF(0,0,1,1));widget.resize(600,400);widget.show();
 QTest::mousePress(&widget,Qt::LeftButton,Qt::NoModifier,QPoint(150,125));
 QTest::mouseMove(&widget,QPoint(450,275));
 QTest::mouseRelease(&widget,Qt::LeftButton,Qt::NoModifier,QPoint(450,275));
 assert(std::abs(widget.crop().x()-.25)<.01&&std::abs(widget.crop().width()-.5)<.01);
 // Corners resize both sides, edges resize one, dragging inside moves, and a click changes nothing.
 auto drag=[&](QPoint from,QPoint to){QTest::mousePress(&widget,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(&widget,(from+to)/2);QTest::mouseMove(&widget,to);QTest::mouseRelease(&widget,Qt::LeftButton,Qt::NoModifier,to);};
 auto is=[&](double x,double y,double w,double h){auto c=widget.crop();return std::abs(c.x()-x)<.01&&std::abs(c.y()-y)<.01&&std::abs(c.width()-w)<.01&&std::abs(c.height()-h)<.01;};
 int changes=0;widget.changed=[&]{++changes;};
 drag({300,200},{360,200});assert(is(.35,.25,.5,.5)&&changes==1);
 drag({300,200},{900,900});assert(is(.5,.5,.5,.5));
 drag({300,200},{180,110});assert(is(.3,.2,.7,.8));
 drag({180,230},{240,260});assert(is(.4,.2,.6,.8));
 const auto kept=widget.crop();const int before=changes;QTest::mouseClick(&widget,Qt::LeftButton,Qt::NoModifier,QPoint(400,200));assert(widget.crop()==kept&&changes==before);
 widget.reset();drag({3,53},{120,140});assert(is(.2,.3,.8,.7));
 widget.setRatio(1);widget.setCrop({.25,.25,.25,.5});drag({300,200},{360,200});assert(std::abs(widget.crop().width()*400-widget.crop().height()*200)<2);
 widget.setRatio(1);assert(std::abs(widget.crop().width()*400/widget.crop().height()/200-1)<.001);
 widget.reset();assert(widget.crop()==QRectF(0,0,1,1));
}
