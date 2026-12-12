// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
#include <deque>
#include <span>
namespace nr {
int regionAt(const Deck&,int frame);
int zeroNear(std::span<const float>,int proposed,int low,int high);
int dragTarget(const Deck&,int index,int target,bool natural);
class History {
    struct Cuts {
        std::vector<Marker> markers;
        int offset=0;
        bool operator==(const Cuts&)const=default;
    };
    bool natural;
    std::deque<Cuts> past,future;
    Deck& deck(Session& s)const{return natural?s.b:s.a;}
    Cuts peek(Session&)const;
    void put(Session&,Cuts);
    bool apply(Session&,Cuts);
public:
    explicit History(bool deckB):natural(deckB){}
    void clear(){past.clear();future.clear();}
    bool canUndo()const{return !past.empty();}
    bool canRedo()const{return !future.empty();}
    bool undo(Session&);
    bool redo(Session&);
    bool nudge(Session&,int samples);
    bool move(Session&,int index,int frame);
    bool add(Session&,int frame);
    bool erase(Session&,int index);
    bool rename(Session&,int index,QString label);
};
}
