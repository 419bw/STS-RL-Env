#pragma once

#include <string>
#include <memory>
#include "src/core/Types.h"
#include "src/core/ForwardDeclarations.h"
#include "src/generated/PotionData.gen.h"

// ==========================================
// 药水基类 (AbstractPotion)
// ==========================================

class AbstractPotion {
public:
    std::string id;
    PotionId potionId = PotionId::NONE;
    PotionRarity rarity = PotionRarity::COMMON;
    ContentPool pool = ContentPool::SHARED;
    PotionTarget targetType;

    explicit AbstractPotion(PotionId pid)
        : id(getPotionDef(pid).name), potionId(pid),
          rarity(getPotionDef(pid).rarity), pool(getPotionDef(pid).pool),
          targetType(getPotionDef(pid).target) {}
    AbstractPotion(std::string i, PotionTarget target = PotionTarget::SELF)
        : id(std::move(i)), targetType(target) {}
    virtual ~AbstractPotion() = default;

    virtual void use(GameEngine& engine, std::shared_ptr<Character> target = nullptr) = 0;
    virtual bool canUse(const GameEngine&) const { return true; }
    virtual int reviveHealAmount(const Character&) const { return 0; }
    virtual bool canUseOutOfCombat() const { return false; }
    virtual void useOutOfCombat(GameEngine&) {}
};
