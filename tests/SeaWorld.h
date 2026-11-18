#pragma once
#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace fleettest {
#define CHECK(test) do { if (!(test)) throw std::runtime_error(std::string(#test)+" at "+std::to_string(__LINE__)); } while(false)
inline J read(const char* name) {
    std::ifstream file(name);J value;CHECK(file && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),value));return value;
}
inline J& field(J& node,const std::string& key) {
    for (auto& pair:node.object) if (pair.first==key) return pair.second;
    node.object.emplace_back(key,J{});return node.object.back().second;
}
inline void erase(J& node,const std::string& key) {
    node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& pair){return pair.first==key;}),node.object.end());
}
inline std::string encode(const J& doc) {std::string text;CHECK(scrp::Json::stringify(doc,text));return text;}
inline void advance(Game& game) {std::string message;CHECK(game.apply({Order::EndTurn},message));}
inline J number(int n) {J value;value.type=J::Type::Number;value.number=n;return value;}
inline J json(const std::string& input) {J node;CHECK(scrp::Json::parse(input,node));return node;}
inline J& actor(J& parent,int id) {
    for (auto& u:field(parent,"units").array) {
        uint64_t value=0;if (scrp::Json::readUInt64(u["id"],value) && value==uint64_t(id)) return u;
    }
    throw std::runtime_error("Missing test unit "+std::to_string(id));
}
inline Game start(const Rules& rules,const Limits& limits,const J& scene,bool setupOnly=false) {
    Game game(rules,limits);game.newGame(1,"romans",-1,{},std::nullopt,3);std::string error;
    if (!game.scenario(scene,error,setupOnly)) throw std::runtime_error(error);
    return game;
}
inline void rejects(Game& game,const J& bad) {
    const auto before=encode(game.snapshot());std::string error;
    CHECK(!game.restore(bad,error));CHECK(encode(game.snapshot())==before);
}
}
