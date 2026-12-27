#include "preview_viewer.hpp"
#include <QTest>
#include <cassert>
#include <cmath>

int main(int argc,char **argv){
 QApplication app(argc,argv);PreviewViewer viewer;viewer.resize(400,300);viewer.show();
 QImage photo(1200,800,QImage::Format_RGB32);photo.fill(Qt::gray);
 viewer.setFrame(photo,photo.size());
 assert(viewer.isFit());assert(std::abs(viewer.imageRect().width()-400)<.01);
 viewer.oneToOne();assert(!viewer.isFit());assert(std::abs(viewer.zoomPercent()-100)<.01);
 auto initial=viewer.imageRect();
 auto anchor=QPointF(230,150);
 viewer.zoomAt(anchor,1.2);
 auto zoomed=viewer.imageRect();
 assert(zoomed.width()>initial.width());
 assert(std::abs((anchor.x()-zoomed.left())/zoomed.width()-(anchor.x()-initial.left())/initial.width())<.001);
 auto draft=photo.scaled(300,200);
 viewer.setFrame(draft,photo.size());assert(viewer.imageRect()==zoomed);
 QTest::mousePress(&viewer,Qt::LeftButton,Qt::NoModifier,QPoint(200,150));
 QTest::mouseMove(&viewer,QPoint(240,175));
 QTest::mouseRelease(&viewer,Qt::LeftButton,Qt::NoModifier,QPoint(240,175));
 assert(viewer.imageRect().left()>zoomed.left());
 QPointF pos(200,150);
 QWheelEvent wheel(pos,viewer.mapToGlobal(pos.toPoint()),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
 auto before=viewer.zoomPercent();QApplication::sendEvent(&viewer,&wheel);assert(viewer.zoomPercent()>before);
 viewer.fit();assert(viewer.isFit());
 QTest::mouseDClick(&viewer,Qt::LeftButton,Qt::NoModifier,pos.toPoint());assert(!viewer.isFit());assert(std::abs(viewer.zoomPercent()-100)<.01);
 viewer.clear();assert(viewer.referenceSize().isEmpty());assert(viewer.isFit());
}
