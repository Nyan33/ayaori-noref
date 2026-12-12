// SPDX-License-Identifier: AGPL-3.0-only
#include "markers.hpp"
#include <iostream>

using namespace nr;
int main()try{
    Session s;s.name="Cues";
    Audio pcm(3000,0);
    for(int i=400;i<924;++i)pcm[i]=(i%40-20)*.012f;
    s.a={freeze(pcm),{{192,216,60,0,false,"C4"},{1192,1216,61,1,false,"C#4"},{2192,2216,62,2,false,"D4"}}};
    auto old=s.a;s.b=s.a;for(auto& m:s.b.markers)m.vowel=-1;
    History a(false),b(true);
    for(int i:{-144,144,0,24}){
        require(a.nudge(s,i)&&s.a.markers.front().start==192+i,"Wrong generated nudge");
        require(!b.nudge(s,i)&&s.b.markers[0].start==216,"B nudged");
    }
    require(a.move(s,0,542)&&s.a.markers[0].start==540,"No zero snap");
    require(a.nudge(s,80)&&s.a.markers[0].start==540,"Manual edit lost");
    require(b.move(s,0,542)&&s.b.markers[0].start==542,"B snapped");
    require(a.move(s,1,1)&&s.a.markers[1].start>s.a.markers[0].start,"Cue crossed neighbour");
    require(a.erase(s,1)&&s.a.markers.size()==2,"Erase");
    require(a.undo(s)&&a.redo(s)&&s.a.markers.size()==2,"History");
    require(a.add(s,777)&&s.a.markers.size()==3,"Split");
    require(a.rename(s,1,"Cut 2"),"Rename");
    while(a.undo(s)){}
    require(s.a.audio==old.audio&&s.a.markers==old.markers&&s.settings.offset==24,"Restore");
    require(s.b.markers[0].start==542&&s.b.audio==s.a.audio,"Independence");
    require(regionAt(s.a,215)==-1&&regionAt(s.a,216)==0&&regionAt(s.a,1216)==1,"Region lookup");
    validate(s);
    std::cout<<"A +/-144, true zero at 540, independent B at 542, protected neighbours, full undo OK\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
