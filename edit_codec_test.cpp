#include "edit_codec.hpp"
#include <cassert>
int main(){
 QJsonArray color;for(int i=0;i<31;++i)color.append(0);color[0]=true;color[4]=21;color[5]=72;color[6]=7;color[7]=180;
 auto c=decodeColor(QString::fromUtf8(QJsonDocument(color).toJson()));assert(c.mono&&c.mixer[1]==72&&c.hsl[0][0]==180);
 color[0]=1;assert(decodeColor(QString::fromUtf8(QJsonDocument(color).toJson())).mono);
 QJsonArray tone;for(int i=0;i<29;++i)tone.append(0);tone[6]=255;tone[7]=0;tone[8]=0;
 auto t=decodeTone(QString::fromUtf8(QJsonDocument(tone).toJson()));assert(t.black==254&&t.white==255&&t.mid==25);
 auto edits=decodeExportEdits(QJsonObject{{"color",QString::fromUtf8(QJsonDocument(color).toJson())},{"creative","{\"amount\":22,\"strength\":80}"}},true);assert(edits.color.mono&&edits.grain.amount==22&&edits.lutStrength==80&&edits.highPrecision);
}
