// SPDX-License-Identifier: AGPL-3.0-only
#include "piano.hpp"
#include "export.hpp"
#include <QCryptographicHash>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace nr::ui {
Prepared::Prepared(const Deck& d,bool b):bytes(voiceBank(d,b)),api(ayaori_plugin_v2(2)),natural(b){
    require(api&&api->bind&&api->role==AY_INSTRUMENT_V2,"NoRef instrument is unavailable");
    if(!b)for(int i=0;i<int(d.markers.size());++i)notes.at(d.markers[i].key).push_back(i);
    auto hash=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
    AyMediaV2 bank{sizeof(bank),0,uint64_t(bytes.size()),reinterpret_cast<const uint8_t*>(bytes.constData()),{}};
    std::memcpy(bank.sha256,hash.constData(),32);
    player=api->create(Rate);
    require(player!=nullptr,"Could not create NoRef instrument");
    if(api->bind(player,&bank)!=AY_OK||api->set(player,7102,1)!=AY_OK){
        api->destroy(player);player=nullptr;
        throw std::runtime_error("The instrument could not bind this bank");
    }
}
Prepared::~Prepared(){if(player)api->destroy(player);}
int Prepared::row(int key){
    if(natural)return key;
    if(key<0||key>=128||notes[key].empty())return -1;
    int result=notes[key][next[key]];
    next[key]=(next[key]+1)%int(notes[key].size());
    return result;
}
Audio Prepared::render(const Deck& d,int index,int key){
    require(index>=0&&index<int(d.markers.size()),"Unknown region");
    if(natural){
        require(api->set(player,7104,float(index/64+1))==AY_OK,"Invalid atonal page");
        key=36+index%64;
    }
    int length=d.end(index)-d.markers[index].start;
    Audio mono(length);
    // End the previous audition before triggering a single full region.
    // The full host can instead sustain 32 simultaneous notes. A panic or
    // reset rewinds round-robin state, so drain to this exact region's end.
    if(++ticket==0)++ticket;
    AyEvent hit{0,AY_ON,0,ticket,0,float(key),1.f,0};
    std::array<float,AY_MAX_BLOCK*2> stereo;
    for(int i=0;i<length;){
        unsigned n=std::min(unsigned(AY_MAX_BLOCK),unsigned(length-i));
        AyBlockV2 block{sizeof(block),n,uint64_t(i),nullptr,stereo.data(),i==0?&hit:nullptr,i==0?1u:0u,0};
        require(api->process(player,&block)==AY_OK,"NoRef instrument rejected an audition block");
        for(unsigned j=0;j<n;++j)mono[i+j]=stereo[j*2];
        i+=int(n);
    }
    return mono;
}
Piano::Piano(const Deck& deck,bool b):d(deck),natural(b){
    setObjectName("piano");setAccessibleName("Playable NoRef key map");
    setFocusPolicy(Qt::StrongFocus);setCursor(Qt::PointingHandCursor);
    setMinimumHeight(76);setMaximumHeight(120);
    setToolTip("Click a lit key to audition it through NoRef. A W S E D F T G Y H U J K play the first octave.");
}
namespace {
bool accidental(int pitch){
    switch(pitch%12){case 1:case 3:case 6:case 8:case 10:return true;default:return false;}
}
}
void Piano::showFor(int index){
    int pitch=natural?36+index%64:d.markers.at(index).key;
    if(!isVisible()||pitch<first||pitch>last||(natural&&index/64!=page)){
        page=natural?index/64:0;
        first=std::max(natural?36:0,pitch-pitch%12);last=std::min(natural?99:127,first+23);
    }
    update();
}
void Piano::invalidate(){bank.reset();light=-1;hide();}
void Piano::build(){
    keys.clear();
    int n=0;
    for(int i=first;i<=last;++i)n+=!accidental(i);
    const double w=(width()-14.)/std::max(1,n);
    double x=7;
    for(int i=first;i<=last;++i){
        auto isBlack=accidental(i);
        bool assigned=natural?page*64+i-36<int(d.markers.size()):
          std::any_of(d.markers.begin(),d.markers.end(),[i](const Marker& m){return m.key==i;});
        QRectF rect=isBlack?QRectF(x-w*.305,5,w*.61,(height()-12)*.59):QRectF(x,5,w,height()-12);
        keys.push_back({rect,i,isBlack,assigned});
        if(!isBlack)x+=w;
    }
}
void Piano::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);ui::screen(p,rect());build();
    for(bool black:{false,true})for(const auto& k:keys)if(k.black==black){
        auto r=k.area.adjusted(.5,.2,-.5,-1.);
        const bool active=k.pitch==light;
        QColor face=active?butter:black?QColor("#242a2d"):(k.active?QColor("#e2e4df"):QColor("#677074"));
        p.setPen(QPen(QColor("#0d1011"),1));
        p.setBrush(face.darker(159));p.drawRoundedRect(r,3,3);
        r.adjust(0,0,0,active?-1.:-5.);
        QLinearGradient g(r.topLeft(),r.bottomLeft());
        g.setColorAt(0,face.darker(136));g.setColorAt(.28,face);g.setColorAt(1,face.lighter(black?140:106));
        p.setBrush(g);p.drawRoundedRect(r,3,3);
        if(k.active){
            auto label=pitchName(natural?36+((k.pitch-36)%64):k.pitch);
            p.setFont(ui::font(11,750));p.setPen(black&&!active?white:ink);
            p.drawText(r.adjusted(0,0,0,-3),Qt::AlignBottom|Qt::AlignHCenter,label);
            if(black&&!active)p.fillRect(QRectF(r.center().x()-4,r.top()+4,8,2),sky);
        }
    }
}
QPoint Piano::keyCenter(int key){
    build();
    for(auto& k:keys)if(k.pitch==key)return {qRound(k.area.center().x()),qRound(k.area.bottom()-12)};
    return {};
}
void Piano::trigger(int key){
    if(!bank||key<first||key>last)return;
    int index=bank->row(natural?page*64+key-36:key);if(index<0||index>=int(d.markers.size()))return;
    try{
        auto mono=bank->render(d,index,key);
        light=key;update();
        if(sound)sound(index,std::move(mono));
        QTimer::singleShot(145,this,[this,key]{if(key==light){light=-1;update();}});
    }catch(const std::exception& e){if(error)error(QString::fromUtf8(e.what()));}
}
void Piano::mousePressEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton)return;
    build();
    for(bool black:{true,false})for(const auto& k:keys)if(k.black==black&&k.area.contains(e->position())){
        if(k.active)trigger(k.pitch);
        return;
    }
}
void Piano::keyPressEvent(QKeyEvent* e){
    auto i=e->key()>=Qt::Key_A&&e->key()<=Qt::Key_Z?QString("AWSEDFTGYHUJK").indexOf(QChar(e->key())):-1;
    if(!e->isAutoRepeat()&&i>=0)trigger(first+int(i));
    else QWidget::keyPressEvent(e);
}
}
