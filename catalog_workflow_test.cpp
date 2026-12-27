#include "catalog_workflow.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <cassert>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);QTemporaryDir dir;assert(dir.isValid());
 auto db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(dir.filePath("catalog.sqlite"));assert(db.open());
 workflow::sql(db,"CREATE TABLE photos(path TEXT PRIMARY KEY, exposure INTEGER DEFAULT 0,saturation INTEGER DEFAULT 0,tone TEXT DEFAULT '',color TEXT DEFAULT '',creative TEXT DEFAULT '',geometry TEXT DEFAULT '')");
 workflow::sql(db,"INSERT INTO photos(path) VALUES('a'),('b')");workflow::init(db);
 {workflow::Transaction tx(db);assert(workflow::record(db,"a",QJsonObject{{"exposure",100}},"Exposure"));assert(!workflow::record(db,"a",QJsonObject{{"exposure",100}},"Same"));assert(workflow::record(db,"a",QJsonObject{{"tone","curve"}},"Tone"));tx.commit();}
 assert(workflow::step(db,"a",false));assert(workflow::read(db,"a").value("tone").toString().isEmpty());assert(workflow::read(db,"a").value("exposure").toInt()==100);
 assert(workflow::step(db,"a",false));assert(workflow::read(db,"a").value("exposure").toInt()==0);assert(!workflow::step(db,"b",false));
 assert(workflow::step(db,"a",true));assert(workflow::read(db,"a").value("exposure").toInt()==100);
 {workflow::Transaction tx(db);workflow::record(db,"a",QJsonObject{{"color","bw"}},"Color");workflow::record(db,"b",QJsonObject{{"color","bw"}},"Paste");tx.commit();}
 assert(!workflow::step(db,"a",true));assert(workflow::step(db,"b",false));assert(workflow::read(db,"a").value("color").toString()=="bw");
 try{workflow::Transaction tx(db);workflow::record(db,"a",QJsonObject{{"exposure",200}},"Aborted");workflow::record(db,"missing",QJsonObject{{"exposure",200}},"Aborted");assert(false);}catch(const std::exception&){}
 assert(workflow::read(db,"a").value("exposure").toInt()==100);
 for(int i=0;i<55;++i){workflow::Transaction tx(db);workflow::record(db,"a",QJsonObject{{"exposure",i}},"Exposure");tx.commit();}
 for(int i=0;i<50;++i)assert(workflow::step(db,"a",false));assert(!workflow::step(db,"a",false));
 QString backup=dir.filePath("backup.sqlite");workflow::backup(db,backup);auto copy=QSqlDatabase::addDatabase("QSQLITE","backup");copy.setDatabaseName(backup);assert(copy.open());assert(workflow::read(copy,"a")==workflow::read(db,"a"));copy.close();
 bool refused=false;try{workflow::backup(db,backup);}catch(...){refused=true;}assert(refused);
 QSet<QString> used;auto one=workflow::outputName(dir.path(),"/a/IMG.nef",".jpg",used);auto two=workflow::outputName(dir.path(),"/b/IMG.nef",".jpg",used);assert(one!=two);QFile existing(two);assert(existing.open(QIODevice::WriteOnly));existing.close();used.clear();assert(workflow::outputName(dir.path(),"/a/IMG.nef",".jpg",used)==one);assert(workflow::outputName(dir.path(),"/b/IMG.nef",".jpg",used)!=two);
}
