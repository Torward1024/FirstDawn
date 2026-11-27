#pragma once
#include "Game.h"

namespace firstdawn {
// The original End of Turn option controls confirmation, not the economic turn.
class TurnFlow {
public:
    bool configure(const scrp::JsonValue& config, std::string& error) {
        const auto& value=config["confirm_end_of_turn"];
        if (!config.isObject() || value.type!=scrp::JsonValue::Type::Bool) {
            error="turn_flow.confirm_end_of_turn must be a boolean";
            return false;
        }
        confirm_=value.boolean; reset(); error.clear(); return true;
    }
    void observe(Order order, bool accepted, bool hadReadyUnit, const Game& game) {
        // Consume a failed automatic attempt too: caps/errors must not retry on idle frames.
        if (order==Order::EndTurn) { reset(); return; }
        if (!accepted) return;
        if (order==Order::Move || order==Order::GoTo || order==Order::AirStrike || order==Order::ReturnToBase || order==Order::Skip || order==Order::Sentry ||
            order==Order::Fortify || order==Order::FoundCity || order==Order::Road || order==Order::Irrigate || order==Order::Mine || order==Order::CleanPollution || order==Order::Railroad || order==Order::Fortress || order==Order::Pillage ||
            order==Order::Disband || order==Order::Trade || order==Order::HelpWonder || order==Order::Embassy || order==Order::Investigate ||
            order==Order::Sabotage || order==Order::StealTechnology || order==Order::Incite)
            pending_=hadReadyUnit && !game.hasReadyUnit();
    }
    bool shouldAdvance(const Game& game, bool busy) const {
        // With no units left (the first-city tutorial), the original waits too.
        return pending_ && !confirm_ && !busy && !game.conquestChoice() && !game.pendingTribe() && !game.units().empty() && !game.hasReadyUnit();
    }
    void reset() { pending_=false; }
    bool confirmationEnabled() const { return confirm_; }
    void setConfirmation(bool value) {confirm_=value;}
private:
    bool confirm_=false, pending_=false;
};
} // namespace firstdawn
