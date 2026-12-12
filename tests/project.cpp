// SPDX-License-Identifier: AGPL-3.0-only
#include "session.hpp"
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
using namespace nr;
int main() try {
    QTemporaryDir root;require(root.isValid(),"tmp");
    Session s;s.name="Five syllables";s.settings={42,24,388,150,true,true,22};
    auto p=root.filePath("one.noref");save(s,p);
    require(load(p).name==s.name,"empty name");
    for(int i=0;i<5;i++)s.replace(i,freeze(Audio(Length,.02f*i)));
    s.reference=60;
    for(auto& t:s.takes){t.pitch={200,.99,2,3000,Length-5000};t.centered=freeze(Audio(Length,.33f));}
    s.a={freeze(Audio(4000,.012f)),{{48,72,48,1,false,"C3"},{2000,2055,49,2,true,"C#3"}}};
    s.b={freeze(Audio(6000,-.7f)),{{0,0,36,-1,false,"Oi!"}}};save(s,p);auto r=load(p);
    for(int i=0;i<5;i++)require(*s.takes[i].raw==*r.takes[i].raw&&*s.takes[i].centered==*r.takes[i].centered&&
        s.takes[i].pitch==r.takes[i].pitch,"take");
    require(r.settings==s.settings&&r.a.markers==s.a.markers&&r.b.markers==s.b.markers&&
            *s.a.audio==*r.a.audio&&*s.b.audio==*r.b.audio,"decks");
    auto bad=s;bad.a.markers[1].start=0;
    bool failed=false;try{save(bad,p);}catch(...){failed=true;}
    require(failed&&load(p).name==s.name,"invalid save preserved prior copy");
    QFile f(p);require(f.open(QIODevice::ReadWrite)&&f.seek(8000)&&f.write("oops",4)==4,"tamper");f.close();
    failed=false;try{load(p);}catch(...){failed=true;}require(failed,"checksum detection");
    for(int n:{0,9,47,707,91817}){
        save(s,p);
        QFile partial(p);
        require(partial.open(QIODevice::ReadWrite)&&partial.resize(n),"truncate");
        partial.close();bool bad=false;
        try{load(p);}catch(const std::exception&){bad=true;}
        require(bad,"Accepted incomplete project");
    }
    bad=s;bad.takes[4].raw=freeze(Audio(Length,std::numeric_limits<float>::quiet_NaN()));
    failed=false;try{save(bad,p);}catch(...){failed=true;}require(failed,"NaN accepted");
    std::cout<<"Empty + full preset, 10 original/processed takes, A/B exact, failed save and damage handling OK\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
