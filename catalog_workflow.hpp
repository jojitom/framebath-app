#pragma once
#include <QtSql>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFileInfo>
#include <QDir>
#include <QSet>
#include <stdexcept>
namespace workflow {
inline const QStringList keys{"exposure","saturation","tone","color","creative","geometry"};
inline void run(QSqlQuery& q){if(!q.exec())throw std::runtime_error(q.lastError().text().toStdString());}
inline void sql(QSqlDatabase db,const QString& s){QSqlQuery q(db);if(!q.exec(s))throw std::runtime_error(q.lastError().text().toStdString());}
struct Transaction{
 QSqlDatabase db;bool done=false;
 explicit Transaction(QSqlDatabase d):db(d){if(!db.transaction())throw std::runtime_error(db.lastError().text().toStdString());}
 void commit(){if(!db.commit())throw std::runtime_error(db.lastError().text().toStdString());done=true;}
 ~Transaction(){if(!done)db.rollback();}
};
inline void init(QSqlDatabase db){
 sql(db,"CREATE TABLE IF NOT EXISTS edit_history(id INTEGER PRIMARY KEY AUTOINCREMENT,path TEXT NOT NULL,before_json TEXT NOT NULL,after_json TEXT NOT NULL,applied INTEGER NOT NULL DEFAULT 1,label TEXT NOT NULL,created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)");
 sql(db,"CREATE INDEX IF NOT EXISTS history_path ON edit_history(path,applied,id)");
}
inline QString encode(const QJsonObject& o){return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));}
inline QJsonObject decode(const QString& s){return QJsonDocument::fromJson(s.toUtf8()).object();}
inline QJsonObject read(QSqlDatabase db,const QString& path){
 QSqlQuery q(db);q.prepare("SELECT "+keys.join(",")+" FROM photos WHERE path=?");q.addBindValue(path);run(q);
 if(!q.next())throw std::runtime_error("Photograph not found in catalog");
 QJsonObject out;for(int i=0;i<keys.size();++i)out.insert(keys[i],i<2?QJsonValue(q.value(i).toInt()):QJsonValue(q.value(i).toString()));return out;
}
inline QJsonObject validate(const QJsonObject& patch){
 QJsonObject out;
 for(const auto& k:keys){if(!patch.contains(k))continue;auto v=patch.value(k);
  if(k=="exposure"||k=="saturation"){if(!v.isDouble())throw std::runtime_error("Invalid exposure or saturation");int lim=k=="exposure"?500:100;out.insert(k,qBound(-lim,v.toInt(),lim));}
  else {if(!v.isString()||v.toString().size()>32*1024*1024)throw std::runtime_error("Invalid adjustment data");out.insert(k,v);}
 }return out;
}
inline void write(QSqlDatabase db,const QString& path,const QJsonObject& patch){
 const auto clean=validate(patch);QStringList fields;QVariantList args;
 for(const auto& k:keys)if(clean.contains(k)){fields<<k+"=?";args<<clean.value(k).toVariant();}
 if(fields.isEmpty())return;
 QSqlQuery q(db);q.prepare("UPDATE photos SET "+fields.join(",")+" WHERE path=?");for(auto v:args)q.addBindValue(v);q.addBindValue(path);run(q);
 if(q.numRowsAffected()!=1)throw std::runtime_error("Photograph not found in catalog");
}
// Caller owns transaction; store only changed adjustment fields.
inline bool record(QSqlDatabase db,const QString& path,const QJsonObject& patch,const QString& label){
 const auto old=read(db,path),clean=validate(patch);QJsonObject before,after;
 for(const auto& k:keys)if(clean.contains(k)&&old.value(k)!=clean.value(k)){before.insert(k,old.value(k));after.insert(k,clean.value(k));}
 if(after.isEmpty())return false;
 QSqlQuery q(db);q.prepare("DELETE FROM edit_history WHERE path=? AND applied=0");q.addBindValue(path);run(q);
 write(db,path,after);
 q.prepare("INSERT INTO edit_history(path,before_json,after_json,label) VALUES(?,?,?,?)");q.addBindValue(path);q.addBindValue(encode(before));q.addBindValue(encode(after));q.addBindValue(label);run(q);
 q.prepare("DELETE FROM edit_history WHERE path=? AND id NOT IN (SELECT id FROM edit_history WHERE path=? ORDER BY id DESC LIMIT 50)");q.addBindValue(path);q.addBindValue(path);run(q);
 return true;
}
inline bool step(QSqlDatabase db,const QString& path,bool redo){
 Transaction tx(db);QSqlQuery q(db);
 q.prepare(QString("SELECT id,before_json,after_json FROM edit_history WHERE path=? AND applied=? ORDER BY id ")+(redo?"ASC":"DESC")+" LIMIT 1");q.addBindValue(path);q.addBindValue(redo?0:1);run(q);
 if(!q.next()){q.finish();tx.commit();return false;}
 auto id=q.value(0);auto patch=decode(q.value(redo?2:1).toString());q.finish();if(patch.isEmpty())throw std::runtime_error("Invalid history record");
 write(db,path,patch);q.prepare("UPDATE edit_history SET applied=? WHERE id=?");q.addBindValue(redo?1:0);q.addBindValue(id);run(q);tx.commit();return true;
}
inline void backup(QSqlDatabase db,const QString& path){
 QFileInfo dest(path);if(dest.exists()||dest.isSymLink())throw std::runtime_error("Backup destination already exists");
 QSqlQuery q(db);q.prepare("VACUUM INTO ?");q.addBindValue(dest.absoluteFilePath());run(q);
}
inline QString outputName(const QString& directory,const QString& source,const QString& extension,QSet<QString>& used){
 const QString base=QFileInfo(source).completeBaseName()+"-edited";QDir dir(directory);
 for(int n=1;n<100000;++n){QString path=dir.absoluteFilePath(base+(n==1?QString():QString("-%1").arg(n))+extension);QFileInfo fi(path);
  if(!fi.exists()&&!fi.isSymLink()&&!used.contains(path)){used.insert(path);return path;}}
 throw std::runtime_error("No unused output filename");
}
}
