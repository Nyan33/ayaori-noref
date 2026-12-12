// SPDX-License-Identifier: AGPL-3.0-only
#include "session.hpp"
#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QSaveFile>
#include <QtEndian>
#include <algorithm>
#include <bit>
#include <cmath>

namespace nr {
QString pitchName(int midi) {
    constexpr std::array<const char*,12> names{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return midi<0||midi>127?QString("—"):QString("%1%2").arg(names[midi%12]).arg(midi/12-1);
}
namespace {
void waveOK(const Wave& a,int limit) {
    if(!a)return;
    require(length(a)>0&&a->size()<=size_t(limit),"Invalid sound length");
    for(float v:*a)require(std::isfinite(v)&&std::abs(v)<=8,"Invalid PCM");
}
void validText(const QString& s) {
    require(!s.trimmed().isEmpty()&&s.toUtf8().size()<=192,"Name must be 1 to 192 UTF-8 bytes");
    for(QChar c:s)require(c.category()!=QChar::Other_Control,"Invalid name");
}
void deckOK(const Deck& d,bool chromatic) {
    waveOK(d.audio,chromatic?MaxA:MaxB);
    require(d.markers.size()<=MaxRegions&&bool(d.audio)==!d.markers.empty(),"Invalid deck");
    int last=-1;
    for(const auto&m:d.markers){
        require(m.start>last&&m.start<length(d.audio)&&m.base>=0&&m.base<length(d.audio),
                "Invalid marker bounds");
        require(m.key>=0&&m.key<128&&m.vowel>=-1&&m.vowel<5,"Invalid region mapping");
        if(!chromatic)require(m.vowel==-1,"No tuning allowed for B");
        validText(m.name);last=m.start;
    }
}
// The hash covers the entire payload including all raw takes. Stream blocks
// instead of holding a second copy of a long B recording in memory.
struct Wire {
    QIODevice& f;
    bool read;
    QCryptographicHash hash{QCryptographicHash::Sha256};
    void bytes(char* p,int n) {
        require(n>=0 && (!read || f.bytesAvailable()>=n+32),"Truncated project");
        auto count=read?f.read(p,n):f.write(p,n);
        require(count==n,"Project I/O failed");
        hash.addData(QByteArrayView(p,n));
    }
    void number(int& x) {
        qint32 v=qToLittleEndian(qint32(x));bytes(reinterpret_cast<char*>(&v),4);
        if(read)x=qFromLittleEndian(v);
    }
    void flag(bool& b) {
        int n=b;number(n);require(n==0||n==1,"Unknown flag");b=n;
    }
    void real(double& d) {
        auto n=qToLittleEndian(std::bit_cast<quint64>(d));bytes(reinterpret_cast<char*>(&n),8);
        if(read)d=std::bit_cast<double>(qFromLittleEndian(n));
    }
    void text(QString& s) {
        auto data=s.toUtf8();int n=int(data.size());number(n);
        require(n>0&&n<=192,"Bad project text");
        if(read)data.resize(n);
        bytes(data.data(),n);
        if(read){s=QString::fromUtf8(data);require(s.toUtf8()==data,"Malformed UTF-8");}
    }
    void audio(Wave& w,int max) {
        int n=length(w);number(n);require(n>=0&&n<=max,"Sound exceeds project limits");
        if(!n){w.reset();return;}
        require(!read||f.bytesAvailable()>=qint64(n)*4+32,"Truncated PCM");
        Audio data;if(read)data.resize(n);
        std::array<quint32,4096> block;
        for(int p=0;p<n;p+=int(block.size())){
            const int count=std::min(n-p,int(block.size()));
            if(!read)for(int j=0;j<count;++j)block[j]=qToLittleEndian(std::bit_cast<quint32>((*w)[p+j]));
            bytes(reinterpret_cast<char*>(block.data()),count*4);
            if(read)for(int j=0;j<count;++j)data[p+j]=std::bit_cast<float>(qFromLittleEndian(block[j]));
        }
        if(read)w=freeze(std::move(data));
    }
    void deck(Deck& d,int limit) {
        audio(d.audio,limit);
        int n=int(d.markers.size());number(n);require(n>=0&&n<=MaxRegions,"Invalid marker count");
        if(read)d.markers.resize(n);
        for(auto&m:d.markers){
            number(m.base);number(m.start);number(m.key);number(m.vowel);flag(m.manual);text(m.name);
        }
    }
    void transfer(Session& s) {
        QByteArray magic("NoRef\x01\r\n",8);bytes(magic.data(),8);
        require(magic==QByteArray("NoRef\x01\r\n",8),"Unsupported NoRef project version");
        text(s.name);number(s.reference);
        auto& c=s.settings;
        number(c.first);number(c.count);number(c.seed);number(c.stretch);
        flag(c.randomize);flag(c.extend);number(c.offset);
        for(auto& t:s.takes){
            audio(t.raw,Length);audio(t.centered,Length);
            real(t.pitch.hz);real(t.pitch.confidence);real(t.pitch.spread);
            number(t.pitch.first);number(t.pitch.last);
        }
        deck(s.a,MaxA);deck(s.b,MaxB);
        if(read)require(f.read(32)==hash.result()&&f.atEnd(),"Project checksum mismatch");
        else require(f.write(hash.result())==32,"Cannot write project checksum");
    }
};
} // namespace

void validate(const Session& s) {
    validText(s.name);
    const auto& c=s.settings;
    require(c.first>=24&&c.first<=96&&c.count>=1&&c.count<=97-c.first&&
            c.stretch>=100&&c.stretch<=300&&c.seed>=0&&c.seed<=999999&&
            c.offset>=-144&&c.offset<=144,"Invalid settings");
    require(s.reference>=-1&&s.reference<128,"Invalid reference");
    for(const auto& t:s.takes){
        waveOK(t.raw,Length);waveOK(t.centered,Length);
        require(!t.raw||length(t.raw)==Length,"Short A take");
        auto p=t.pitch;
        require(std::isfinite(p.hz)&&p.hz>=0&&p.hz<Rate/2&&std::isfinite(p.confidence)&&
                p.confidence>=0&&p.confidence<=1&&std::isfinite(p.spread)&&p.spread>=0&&
                p.first>=0&&p.first<=p.last&&p.last<=length(t.raw),"Bad pitch data");
        require(!t.centered||(p.valid()&&length(t.centered)==Length&&s.reference>=0),"Orphan preview");
    }
    deckOK(s.a,true);deckOK(s.b,false);
}
void save(const Session& project,const QString& path) {
    validate(project);
    QSaveFile file(path);file.setDirectWriteFallback(false);
    require(file.open(QIODevice::WriteOnly),"Cannot open the project for saving");
    Session temp=project;
    Wire{file,false}.transfer(temp);
    require(file.commit(),"Could not atomically save the project");
}
Session load(const QString& path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly)&&file.size()<=qint64(MaxA+MaxB+10*Length)*4+5000000,
            "Missing or oversized project");
    Session result;
    Wire{file,true}.transfer(result);
    validate(result);
    return result;
}
} // namespace nr
