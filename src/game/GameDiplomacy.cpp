#include "Game.h"
#include <algorithm>

namespace firstdawn {
bool Game::contactDue(int owner) const {
    if (!rules_.diplomacy.enabled || owner<=0 || size_t(owner)>=rules_.civilizations.size()) return false;
    const auto found=contacts_.find(owner);
    // Subtraction keeps the boundary safe even at the largest turn counter.
    return found==contacts_.end() || (turn_>=found->second.turn && turn_-found->second.turn>=rules_.diplomacy.contactInterval);
}
bool Game::canMeet(int owner) const {
    if (!rules_.diplomacy.enabled || owner<=0 || size_t(owner)>=rules_.civilizations.size()) return false;
    return std::any_of(units_.begin(),units_.end(),[&](const Unit& unit) {
        const auto* cell=tile(unit.x,unit.y);
        return unit.owner==owner && !unit.transport && cell && cell->visible &&
            rules_.terrains[size_t(cell->terrain)].land && rules_.units[size_t(unit.type)].domain==Domain::Land;
    });
}
bool Game::diplomaticAudience(const Command& command,std::string& message) {
    auto fail=[&](const char* key){message=key;return false;};
    if (!rules_.diplomacy.enabled) return fail("notice.unsupported_order");
    if (command.name=="request") {
        if (conquestChoice()) return fail("notice.choose_captured_technology");
        if (audience_.owner>=0) return fail("notice.finish_audience");
        if (!canMeet(command.dx)) return fail("notice.no_emissary");
        if (!contactDue(command.dx)) return fail("notice.audience_recent");
        audience_={command.dx,false};message="notice.audience_requested";return true;
    }
    if (audience_.owner<0 || command.dx!=audience_.owner) return fail("notice.no_audience");
    if (command.name=="receive" && !audience_.received) {
        audience_.received=true;message="notice.audience_received";return true;
    }
    if ((command.name=="decline" && !audience_.received) || (command.name=="leave" && audience_.received)) {
        auto& contact=contacts_[audience_.owner];contact.turn=turn_;contact.received=contact.received || audience_.received;
        message=audience_.received ? "notice.audience_ended" : "notice.audience_declined";
        audience_={};return true;
    }
    return fail("notice.invalid_audience_choice");
}
} // namespace firstdawn
