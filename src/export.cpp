// SPDX-License-Identifier: AGPL-3.0-only
#include "export.hpp"
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>
#include <algorithm>
#include <bit>
#include <cmath>

namespace nr {
namespace {
void put(QByteArray& out,quint32 value,int length=4){
    auto le=qToLittleEndian(value);
    out.append(reinterpret_cast<const char*>(&le),length);
}
void chunk(QByteArray& out,const char* id,const QByteArray& data){
    out.append(id,4);put(out,quint32(data.size()));out+=data;
    if(data.size()&1)out.append('\0');
}
QByteArray header(const Deck& d,bool floating){
    const int frames=length(d.audio),stride=floating?4:3;
    QByteArray content="WAVE",fmt;
    put(fmt,floating?3:1,2);put(fmt,1,2);put(fmt,Rate);put(fmt,Rate*stride);
    put(fmt,stride,2);put(fmt,stride*8,2);
    if(floating)put(fmt,0,2);
    chunk(content,"fmt ",fmt);
    if(floating){
        QByteArray fact;put(fact,frames);chunk(content,"fact",fact);
    }
    QByteArray points,descriptions="adtl";
    put(points,unsigned(d.markers.size()));
    for(int i=0;i<int(d.markers.size());++i){
        auto& m=d.markers[i];
        put(points,i+1);put(points,m.start);points+="data";put(points,0);put(points,0);put(points,m.start);
        QByteArray title;put(title,i+1);title+=m.name.toUtf8();title.append('\0');
        chunk(descriptions,"labl",title);
        QByteArray range;put(range,i+1);put(range,d.end(i)-m.start);range+="rgn ";
        put(range,0);put(range,0); // four zero WORD fields
        chunk(descriptions,"ltxt",range);
    }
    chunk(content,"cue ",points);chunk(content,"LIST",descriptions);
    quint32 lengthBytes=frames*stride;
    content+="data";put(content,lengthBytes);
    QByteArray out="RIFF";
    put(out,quint32(content.size())+lengthBytes+(lengthBytes&1));
    out+=content;return out;
}
QByteArray bankHeader(const Deck& d,bool natural){
    // No paths or labels: all editable details stay in .noref and the
    // sidecar. The host can pin this immutable media file by SHA-256.
    QByteArray b="NRB1";
    put(b,1);put(b,Rate);put(b,natural?1:0);put(b,quint32(d.markers.size()));put(b,length(d.audio));
    for(int i=0;i<int(d.markers.size());++i){
        auto& m=d.markers[i];
        put(b,m.start);put(b,d.end(i));put(b,natural?255:m.key);
    }
    return b;
}
QByteArray regionMap(const Deck& d,bool b){
    QJsonArray rows;
    for(int i=0;i<int(d.markers.size());++i){
        const auto& m=d.markers[i];
        QJsonObject row{{"cueId",i+1},{"name",m.name},{"start",m.start},{"endExclusive",d.end(i)},
            {"manual",m.manual}};
        if(!b){row["midi"]=m.key;row["note"]=pitchName(m.key);
            if(m.vowel>=0)row["vowel"]=Vowels[m.vowel];}
        rows.push_back(row);
    }
    return QJsonDocument(QJsonObject{{"format","NoRef cue map 1"},{"deck",b?"B":"A"},
        {"sampleRate",Rate},{"channels",1},{"frames",length(d.audio)},{"regions",rows}}).toJson();
}
}
QByteArray voiceBank(const Deck& d,bool natural){
    require(d.audio&&!d.markers.empty(),"An empty bank cannot be played");
    auto image=bankHeader(d,natural);
    image.reserve(image.size()+length(d.audio)*4);
    if constexpr(std::endian::native==std::endian::little){
        image.append(reinterpret_cast<const char*>(d.audio->data()),qsizetype(d.audio->size()*4));
    }else{
        for(auto v:*d.audio)put(image,std::bit_cast<quint32>(v));
    }
    return image;
}
void exportDeck(const Session& s,bool b,FileFormat format,const QString& path){
    validate(s);
    const auto& d=b?s.b:s.a;
    require(d.audio&&d.markers.size(),"Choose a populated deck first");
    QSaveFile file(path);file.setDirectWriteFallback(false);
    require(file.open(QIODevice::WriteOnly),"Cannot open the destination");
    auto emitBlock=[&](const QByteArray& data){require(file.write(data)==data.size(),"Export failed");};
    if(format==FileFormat::Map)emitBlock(regionMap(d,b));
    else{
        const bool bank=format==FileFormat::Bank,floating=bank||format==FileFormat::Float32;
        emitBlock(bank?bankHeader(d,b):header(d,floating));
        QByteArray data;data.reserve(65536);
        for(float x:*d.audio){
            if(floating)put(data,std::bit_cast<quint32>(x));
            else{
                qint32 v=qint32(std::llround(std::clamp(double(x),-1.,1.)*8388608.));
                put(data,quint32(std::clamp(v,-8388608,8388607)),3);
            }
            if(data.size()>=65532){emitBlock(data);data.resize(0);}
        }
        if(!floating&&(length(d.audio)&1))data.append('\0');
        emitBlock(data);
    }
    require(file.commit(),"Could not atomically export the selected deck");
}
}
