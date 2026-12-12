// SPDX-License-Identifier: AGPL-3.0-only
#include "markers.hpp"
#include <algorithm>
#include <cmath>

namespace nr {
int regionAt(const Deck& d,int frame){
    if(frame<0||frame>=length(d.audio))return -1;
    auto it=std::upper_bound(d.markers.begin(),d.markers.end(),frame,
        [](int f,const Marker& m){return f<m.start;});
    return int(it-d.markers.begin())-1;
}
int zeroNear(std::span<const float> pcm,int proposed,int low,int high){
    require(low>=0&&low<=high&&size_t(high)<pcm.size(),"Invalid cue bounds");
    const int center=std::clamp(proposed,low,high);
    if(pcm[center]==0)return center;
    // Keep an edit close to the pointer. Within +/-1.5 ms, choose the
    // closest sign change and the side of it nearest zero.
    int result=center;double best=1e6;
    for(int i=std::max(low,center-72);i<=std::min(high,center+72);++i){
        double cost=std::abs(i-center)+16.*std::abs(pcm[i]);
        auto nearSide=[&](int j){return pcm[i]*pcm[j]<0&&std::abs(pcm[i])<=std::abs(pcm[j]);};
        if(pcm[i]!=0&&!(i>0&&nearSide(i-1))&&!(size_t(i+1)<pcm.size()&&nearSide(i+1)))
            cost+=1000;
        if(cost<best){best=cost;result=i;}
    }
    return result;
}
int dragTarget(const Deck& d,int index,int target,bool natural){
    require(index>=0&&index<int(d.markers.size()),"Unknown region");
    const int low=index?d.markers[index-1].start+1:0,high=d.end(index)-1;
    return natural?std::clamp(target,low,high):zeroNear(*d.audio,target,low,high);
}
History::Cuts History::peek(Session& s)const{
    return {deck(s).markers,natural?0:s.settings.offset};
}
void History::put(Session& s,Cuts c){
    deck(s).markers=std::move(c.markers);
    if(!natural)s.settings.offset=c.offset;
}
bool History::apply(Session& s,Cuts c){
    auto old=peek(s);
    if(old==c)return false;
    past.push_back(std::move(old));if(past.size()>48)past.pop_front();
    put(s,std::move(c));future.clear();return true;
}
bool History::undo(Session& s){
    if(!canUndo())return false;
    future.push_back(peek(s));put(s,std::move(past.back()));past.pop_back();return true;
}
bool History::redo(Session& s){
    if(!canRedo())return false;
    past.push_back(peek(s));put(s,std::move(future.back()));future.pop_back();return true;
}
bool History::nudge(Session& s,int samples){
    if(natural||samples< -144||samples>144||!s.a.audio)return false;
    auto c=peek(s);c.offset=samples;
    for(int i=0;i<int(c.markers.size());++i){
        auto& m=c.markers[i];if(m.manual)continue;
        int low=i?c.markers[i-1].start+1:0;
        int high=s.a.end(i)-1;
        m.start=zeroNear(*s.a.audio,m.base+samples,low,high);
    }
    return apply(s,std::move(c));
}
bool History::move(Session& s,int index,int frame){
    auto& d=deck(s);
    if(index<0||index>=int(d.markers.size()))return false;
    int f=dragTarget(d,index,frame,natural);
    if(f==d.markers[index].start)return false;
    auto c=peek(s);
    c.markers[index].start=f;c.markers[index].manual=true;
    return apply(s,std::move(c));
}
bool History::add(Session& s,int frame){
    auto& d=deck(s);auto& marks=d.markers;
    if(marks.empty()||marks.size()>=MaxRegions||frame<0||frame>=length(d.audio))return false;
    int near=regionAt(d,frame);
    if(near>=0&&marks[near].start==frame)return false;
    int low=near<0?0:marks[near].start+1;
    int high=near<0?marks[0].start-1:d.end(near)-1;
    if(low>high)return false;
    int exact=natural?frame:zeroNear(*d.audio,frame,low,high);
    auto c=peek(s);
    auto m=marks[std::max(near,0)];m.base=m.start=exact;m.manual=true;
    m.name=(natural?"Cut ":"Slice ")+QString::number(marks.size()+1);
    c.markers.insert(c.markers.begin()+near+1,std::move(m));
    return apply(s,std::move(c));
}
bool History::erase(Session& s,int index){
    auto c=peek(s);if(index<0||index>=int(c.markers.size())||c.markers.size()==1)return false;
    c.markers.erase(c.markers.begin()+index);
    return apply(s,std::move(c));
}
bool History::rename(Session& s,int index,QString title){
    auto c=peek(s);title=title.trimmed();
    if(index<0||index>=int(c.markers.size())||title.isEmpty()||title.toUtf8().size()>192)return false;
    for(const QChar ch:title)if(ch.category()==QChar::Other_Control)return false;
    c.markers[index].name=title;
    return apply(s,std::move(c));
}
}
