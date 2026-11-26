#pragma once
#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace firstdawn {
template<class Pointer>
void orderUnitStack(std::vector<Pointer>& members) {
    if (members.size()<2) return;
    // Saves without links use the ring produced by inserting slots in ascending order.
    std::sort(members.begin(),members.end(),[](auto a,auto b) {
        if (a->stackOrder!=b->stackOrder) return a->stackOrder<b->stackOrder;
        return a->rosterSlot>b->rosterSlot;
    });
    const auto head=std::min_element(members.begin(),members.end(),[](auto a,auto b){return a->rosterSlot<b->rosterSlot;});
    std::rotate(members.begin(),head,members.end());
}

template<class Roster>
auto groupUnitStacks(Roster& roster,int width,int exceptOwner=-1) {
    using Pointer=decltype(&roster.front());
    std::unordered_map<std::size_t,std::vector<Pointer>> stacks;
    for (auto& u:roster) if (u.owner!=exceptOwner)
        stacks[std::size_t(u.y)*width+u.x].push_back(&u);
    for (auto& entry:stacks) orderUnitStack(entry.second);
    return stacks;
}
} // namespace firstdawn
