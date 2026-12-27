#include "tonewidgets.hpp"
#include "colorwidgets.hpp"
#include "edit_codec.hpp"
#include <QtTest>
#include <cassert>
int main(int argc,char** argv){
 QApplication app(argc,argv);
 Tone t;assert(t.identityCurves());assert(std::abs(t.curve(0,.37)-.37)<1e-10);
 t.custom[0]={{0,12},{85,60},{170,205},{255,245}};assert(Tone::valid(t.custom[0]));assert(!t.identityCurves());assert(std::abs(t.curve(0,85./255)-60./255)<1e-10);
 double previous=0;for(int i=0;i<=1000;++i){double v=t.curve(0,i/1000.);assert(v>=previous&&v>=0&&v<=1);previous=v;}
 assert(std::abs(ExtendedEditor::curve(t,0,-.1)-(-.1+12./255))<1e-10);
 assert(std::abs(ExtendedEditor::curve(t,0,1.1)-(1.1+245./255-1))<1e-10);
 ToneTable table(t);assert(std::abs(table.map(.4,0)-t.map(.4,1))<.0005);
 QJsonArray encoded;for(int v:{0,0,0,0,0,0,0,255,100})encoded.append(v);for(auto row:t.curves)for(int v:row)encoded.append(v);
 QJsonArray all;for(auto row:t.custom){QJsonArray points;for(auto p:row)points.append(QJsonArray{p[0],p[1]});all.append(points);}encoded.append(all);
 auto decoded=decodeTone(QString::fromUtf8(QJsonDocument(encoded).toJson()));assert(decoded.custom==t.custom);
 assert(!Tone::valid({{0,0},{50,60},{50,90},{255,255}}));
 Tone editable;CurveWidget widget(&editable);widget.resize(250,220);widget.show();QCoreApplication::processEvents();
 int changes=0;widget.changed=[&]{++changes;};
 auto added=widget.screen({100,180}).toPoint();QTest::mouseClick(&widget,Qt::LeftButton,Qt::NoModifier,added);assert(editable.custom[0].size()==6&&changes==1);
 QTest::mouseClick(&widget,Qt::RightButton,Qt::NoModifier,added);assert(editable.custom[0].size()==5&&changes==2);
 editable.resetCurve(0);assert(editable.identityCurves());
 GradeWheel wheel;wheel.resize(220,154);wheel.show();QCoreApplication::processEvents();int h=-1,s=-1;wheel.changed=[&](int a,int b){h=a;s=b;};
 QTest::mouseClick(&wheel,Qt::LeftButton,Qt::NoModifier,QPoint(160,77));assert(h==0&&s>60&&s<90);QTest::mouseDClick(&wheel,Qt::LeftButton,Qt::NoModifier,QPoint(160,77));assert(h==0&&s==0);
}
