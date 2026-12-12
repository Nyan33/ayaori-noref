// SPDX-License-Identifier: AGPL-3.0-only
#include "slices.hpp"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace nr::ui {
namespace {constexpr int L=15;}
Slices::Slices(const Deck& deck,bool b,QScrollBar* track):d(deck),natural(b),visible(length(deck.audio)),scroll(track){
    setObjectName("slices");setAccessibleName("Region waveform");
    setFocusPolicy(Qt::StrongFocus);setMouseTracking(true);
    setMinimumSize(450,165);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setToolTip("Right-click to hear a region. Drag a flag. Double-click to split. Delete removes a flag. Wheel zooms.");
    setContextMenuPolicy(Qt::PreventContextMenu);
    connect(scroll,&QScrollBar::valueChanged,this,[this](int x){scrollTo(x);});scrollTo(0);
}
void Slices::scrollTo(int x){
    QSignalBlocker b(scroll);
    start=std::clamp(x,0,length(d.audio)-visible);
    scroll->setRange(0,length(d.audio)-visible);scroll->setPageStep(visible);scroll->setValue(start);
    scroll->setSingleStep(std::max(1,visible/10));
    wave={};update();
}
void Slices::zoom(double factor,int focus){
    if(drag>=0)return;
    const int size=length(d.audio);
    int target=focus<0?d.markers[selected].start:focus;
    const int width=std::clamp(qRound(visible*factor),std::min(size,Rate/40),size);
    int origin=target-qRound(width*(focus<0?.15:double(target-start)/visible));
    visible=width;scrollTo(origin);
}
int Slices::toFrame(int x)const{
    return std::clamp(start+qRound(double(x-L)*visible/std::max(1,width()-2*L)),0,length(d.audio)-1);
}
int Slices::toX(int frame)const{
    return L+qRound((frame-start)*double(width()-2*L)/visible);
}
int Slices::hit(int x)const{
    int best=-1,dist=9;
    for(int i=0;i<int(d.markers.size());++i){
        int delta=std::abs(toX(d.markers[i].start)-x);
        if(delta<dist){dist=delta;best=i;}
    }
    return best;
}
void Slices::select(int idx,bool reveal){
    selected=std::clamp(idx,0,int(d.markers.size())-1);
    int at=d.markers[selected].start;
    if(reveal&&(at<start||at>=start+visible))scrollTo(at-visible/5);
    if(changed)changed();
    update();
}
void Slices::cache(){
    if(!wave.isNull()&&wave.size()==size())return;
    wave=QPixmap(size());wave.fill(Qt::transparent);QPainter p(&wave);
    const int w=width()-2*L,h=height()-78,mid=h/2+46;
    p.setPen(QPen(QColor("#344144"),1));
    for(int i=0;i<=12;++i)p.drawLine(L+i*w/12,37,L+i*w/12,height()-24);
    p.setPen(QPen(QColor("#273639"),1));
    for(int i=-2;i<=2;++i)p.drawLine(L,mid+h*i/4,L+w,mid+h*i/4);
    p.setPen(QPen(natural?QColor("#f5bf7c"):QColor("#87d1c5"),1.15));
    auto begin=d.audio->begin()+start;
    for(int i=0;i<w;++i){
        auto first=std::int64_t(i)*visible/w;
        auto last=std::max(first+1,std::int64_t(i+1)*visible/w);
        auto [lo,hi]=std::minmax_element(begin+first,begin+last);
        auto py=[&](float v){return mid-std::clamp(double(v),-1.,1.)*h*.48;};
        p.drawLine(QPointF(i+L,py(*hi)-.6),QPointF(i+L,py(*lo)+.6));
    }
}
void Slices::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    ui::screen(p,rect());cache();p.drawPixmap(0,0,wave);
    p.setClipRect(rect().adjusted(7,7,-7,-7));
    p.setFont(ui::font(11,650));p.setPen(dim);
    for(int i=0;i<=6;++i){
        double seconds=(start+visible*i/6.)/Rate;
        int x=L+(width()-2*L)*i/6;
        p.drawText(QRect(std::clamp(x-32,12,width()-76),height()-26,64,16),Qt::AlignCenter,
            QString::number(seconds,'f',visible<Rate*2?3:2)+"s");
    }
    p.setClipRect(rect().adjusted(10,8,-10,-26));
    auto pos=[&](int i){return i==drag?preview:d.markers[i].start;};
    for(int i=0;i<int(d.markers.size());++i){
        const auto& m=d.markers[i];
        int x=toX(pos(i)),next=toX(i+1<int(d.markers.size())?pos(i+1):length(d.audio));
        if(next<10||x>width()-10)continue;
        int left=std::max(x,9),right=std::min(width()-9,next);
        if(right<=left)continue;
        const bool active=i==selected;
        const auto tint=active?butter:(natural?white:sky);
        if(active)p.fillRect(left,34,right-left,height()-60,QColor(246,192,103,23));
        p.setPen(QPen(active?butter:QColor("#6b8787"),active?2:1));
        if(x>=10)p.drawLine(x,11,x,height()-27);
        int limit=right-left;
        if(limit>=6){
            p.fillRect(left,12,limit-2,21,active?tint:QColor("#2b393a"));
            p.setPen(active?ink:tint);
            if(limit>26){
                auto text=fontMetrics().elidedText(m.name,Qt::ElideRight,limit-9);
                p.drawText(QRect(left+5,12,limit-9,21),Qt::AlignVCenter|Qt::AlignLeft,text);
            }
        }
        if(x>=10&&limit>9){
            p.setPen(Qt::NoPen);p.setBrush(tint);p.drawPolygon(QPolygon{{x,32},{x+8,32},{x,40}});
        }
    }
}
void Slices::cancel(){
    drag=-1;setCursor(Qt::ArrowCursor);update();
}
void Slices::mousePressEvent(QMouseEvent* e){
    int x=e->position().toPoint().x(),at=toFrame(x),idx=regionAt(d,at);
    if(e->button()==Qt::RightButton){
        cancel();
        if(idx>=0){select(idx,false);if(play)play(idx);}
        return;
    }
    if(e->button()!=Qt::LeftButton)return;
    int marker=hit(x);
    if(marker>=0){
        drag=marker;preview=rawTarget=d.markers[drag].start;x0=x;select(marker,false);
        setCursor(Qt::SizeHorCursor);
    }else if(idx>=0)select(idx,false);
}
void Slices::mouseMoveEvent(QMouseEvent* e){
    int x=e->position().toPoint().x();
    if(drag<0){setCursor(hit(x)>=0?Qt::SizeHorCursor:Qt::ArrowCursor);return;}
    rawTarget=d.markers[drag].start+qRound((x-x0)*double(visible)/std::max(1,width()-2*L));
    preview=dragTarget(d,drag,rawTarget,natural);update();
}
void Slices::mouseReleaseEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton||drag<0)return;
    int index=drag;cancel();if(moved&&rawTarget!=d.markers[index].start)moved(index,rawTarget);
}
void Slices::mouseDoubleClickEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton)return;
    cancel();int x=e->position().toPoint().x();
    if(hit(x)<0&&split)split(toFrame(x));
}
void Slices::wheelEvent(QWheelEvent* e){
    if(int steps=e->angleDelta().y())zoom(steps>0?.6:1./.6,toFrame(e->position().toPoint().x()));
    e->accept();
}
void Slices::keyPressEvent(QKeyEvent* e){
    switch(e->key()){
    case Qt::Key_Left:select(selected-1);break;
    case Qt::Key_Right:select(selected+1);break;
    case Qt::Key_Escape:cancel();break;
    case Qt::Key_Space:if(play)play(selected);break;
    case Qt::Key_Delete:cancel();if(erase)erase();break;
    default:QWidget::keyPressEvent(e);
    }
}
}
