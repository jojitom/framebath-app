#include "reset_slider.hpp"
#include "controls.hpp"
#include <QApplication>
#include <QTest>
#include <QStyleOptionSlider>
#include <cassert>

static QPoint handle(const ResetSlider& slider){
 QStyleOptionSlider option;option.initFrom(&slider);
 option.orientation=slider.orientation();option.minimum=slider.minimum();option.maximum=slider.maximum();
 option.sliderPosition=slider.sliderPosition();option.sliderValue=slider.value();
 return slider.style()->subControlRect(QStyle::CC_Slider,&option,QStyle::SC_SliderHandle,&slider).center();
}
int main(int argc,char **argv){
 QApplication app(argc,argv);theme::apply(app);
 ResetSlider slider(Qt::Horizontal);slider.resize(240,24);slider.setRange(-100,255);slider.show();
 for(int def:{0,25,50,100,255}){
  slider.setDefaultValue(def);slider.setValue(70);
  QWheelEvent wheel(QPointF(handle(slider)),QPointF(slider.mapToGlobal(handle(slider))),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
  QApplication::sendEvent(&slider,&wheel);
  assert(slider.value()==70);assert(!wheel.isAccepted());
  auto pos=handle(slider);QTest::mouseDClick(&slider,Qt::LeftButton,Qt::NoModifier,pos);
  QTest::mouseRelease(&slider,Qt::LeftButton,Qt::NoModifier,pos);
  assert(slider.value()==def);
 }
 slider.setValue(0);QTest::keyClick(&slider,Qt::Key_Right);assert(slider.value()==1);
 return 0;
}
