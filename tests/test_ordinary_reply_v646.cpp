#include "ca/backends/newcamd/CwGenerationBoundary.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::ca::newcamd;
static void check(bool v) { if (!v) std::abort(); }
int main() {
    for (bool evenAbsent : {false,true}) {
        for (bool oddAbsent : {false,true}) {
            std::array<unsigned,2> generation{{1,2}};
            bool accepted=false;
            accepted |= applyNonemptyReply(evenAbsent,[&]{generation[0]=3;});
            accepted |= applyNonemptyReply(oddAbsent,[&]{generation[1]=4;});
            check(generation[0]==(evenAbsent?1U:3U));
            check(generation[1]==(oddAbsent?2U:4U));
            check(accepted==(!evenAbsent||!oddAbsent));
        }
    }
    unsigned untouched=0;
    check(!applyNonemptyReply(true,[&]{++untouched;}));
    check(untouched==0);
    std::cout<<"V646 absent-half policy tests passed\n";
}
