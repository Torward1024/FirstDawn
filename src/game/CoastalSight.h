#pragma once
#include "data/Rules.h"

namespace firstdawn {
struct CoastSquare { bool water,city; };
struct CoastContact {
    bool seesOther=false, seenByOther=false;
    bool reportOther=false, reportMover=false;
    bool lookoutAlert=false;
};
bool coastalCitySees(const UnitRule& mover,int distance,bool human,bool explored);
CoastContact coastalContact(const UnitRule& mover,CoastSquare from,const UnitRule& other,CoastSquare to,
    int distance,bool peace);
}
