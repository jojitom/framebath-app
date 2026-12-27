#include "render_cache.hpp"
#include <QTemporaryFile>
#include <cassert>
int main(){
 QTemporaryFile file;assert(file.open());assert(file.write("original")==8);assert(file.flush());
 auto stamp=sourceStamp(file.fileName());assert(!stamp.isEmpty());
 auto plain=renderKey(stamp,0,0,false,false);
 auto adjusted=renderKey(stamp,100,0,false,false);
 auto detail=renderKey(stamp,0,0,true,false);
 auto precision=renderKey(stamp,0,0,false,true);
 assert(plain!=adjusted&&plain!=detail&&plain!=precision);
 assert(renderKey({},0,0,false,false).isEmpty());
 RenderCache cache(8);
 QImage first(32,32,QImage::Format_RGB32);first.fill(Qt::red);
 QImage second(32,32,QImage::Format_RGB32);second.fill(Qt::green);
 QImage third(32,32,QImage::Format_RGB32);third.fill(Qt::blue);
 cache.put(plain,first);cache.put(adjusted,second);
 assert(cache.get(plain)==first); // Touch first; adjusted is least recently used.
 cache.put(detail,third);assert(cache.get(adjusted).isNull());assert(cache.get(plain)==first);assert(cache.get(detail)==third);
 assert(cache.cost()<=8);
 QImage huge(128,128,QImage::Format_RGB32);huge.fill(Qt::black);cache.put(precision,huge);assert(cache.get(precision).isNull());
 assert(file.write("modified")==8);assert(file.flush());auto changed=sourceStamp(file.fileName());assert(stamp!=changed);
 assert(cache.get(renderKey(changed,0,0,false,false)).isNull());
}
