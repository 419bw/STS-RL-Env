#pragma once

#include "src/core/ForwardDeclarations.h"
#include <string>
#include <memory>

enum class IntentType {
    ATTACK,
    DEFEND,
    BUFF,
    DEBUFF,
    ATTACK_DEFEND,
    ATTACK_DEBUFF,
    DEFEND_BUFF,
    UNKNOWN,
    STUN
};

inline bool hasAttack(IntentType type) {
    return type == IntentType::ATTACK || type == IntentType::ATTACK_DEFEND || type == IntentType::ATTACK_DEBUFF;
}

inline bool hasDefend(IntentType type) {
    return type == IntentType::DEFEND || type == IntentType::ATTACK_DEFEND || type == IntentType::DEFEND_BUFF;
}

inline bool hasSpecial(IntentType type) {
    return type == IntentType::BUFF || type == IntentType::DEBUFF || type == IntentType::ATTACK_DEBUFF || type == IntentType::DEFEND_BUFF || type == IntentType::UNKNOWN;
}

inline std::string intentTypeToString(IntentType type) {
    switch (type) {
        case IntentType::ATTACK: return "ATTACK";
        case IntentType::DEFEND: return "DEFEND";
        case IntentType::BUFF: return "BUFF";
        case IntentType::DEBUFF: return "DEBUFF";
        case IntentType::ATTACK_DEFEND: return "ATTACK_DEFEND";
        case IntentType::ATTACK_DEBUFF: return "ATTACK_DEBUFF";
        case IntentType::DEFEND_BUFF: return "DEFEND_BUFF";
        case IntentType::UNKNOWN: return "UNKNOWN";
        case IntentType::STUN: return "STUN";
        default: return "UNDEFINED";
    }
}

struct Intent {
    IntentType type = IntentType::ATTACK;
    int base_damage = -1;
    int hit_count = 1;
    int effect_value = 0;
    std::weak_ptr<Character> target;
    bool visible = true;
    int move_id = -1;
    std::string move_name;

    Intent() = default;

    Intent(IntentType t, int dmg, int hits, int effect, std::weak_ptr<Character> tgt)
        : type(t), base_damage(dmg), hit_count(hits), effect_value(effect), target(std::move(tgt)) {}

    Intent& withMove(int id, const std::string& name) {
        this->move_id = id;
        this->move_name = name;
        return *this;
    }

    Intent& setVisible(bool vis) {
        this->visible = vis;
        return *this;
    }

    static Intent attack(int dmg, int hits, std::weak_ptr<Character> tgt) {
        return Intent(IntentType::ATTACK, dmg, hits, 0, std::move(tgt));
    }

    static Intent defend(int block) {
        return Intent(IntentType::DEFEND, 0, 1, block, {});
    }

    static Intent buff(int effect = 0) {
        return Intent(IntentType::BUFF, 0, 1, effect, {});
    }

    static Intent debuff(std::weak_ptr<Character> tgt, int effect = 0) {
        return Intent(IntentType::DEBUFF, 0, 1, effect, std::move(tgt));
    }

    static Intent attackDefend(int dmg, int hits, int block, std::weak_ptr<Character> tgt) {
        return Intent(IntentType::ATTACK_DEFEND, dmg, hits, block, std::move(tgt));
    }

    static Intent attackDebuff(int dmg, int hits, std::weak_ptr<Character> tgt, int effect = 0) {
        return Intent(IntentType::ATTACK_DEBUFF, dmg, hits, effect, std::move(tgt));
    }

    static Intent defendBuff(int block) {
        return Intent(IntentType::DEFEND_BUFF, 0, 1, block, {});
    }

    static Intent unknown(int effect = 0) {
        return Intent(IntentType::UNKNOWN, 0, 1, effect, {});
    }

    static Intent stun() {
        return Intent(IntentType::STUN, 0, 1, 0, {});
    }
};

std::string Intent_DebugString(const Intent& intent);
