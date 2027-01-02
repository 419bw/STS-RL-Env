#include "src/potion/AbstractPotion.h"
#include <algorithm>
#include "src/character/Character.h"

class FairyPotion final : public AbstractPotion {
public:
    FairyPotion() : AbstractPotion(PotionId::FAIRY_POTION) {}

    void use(GameEngine&, std::shared_ptr<Character>) override {}

    bool canUse(const GameEngine&) const override {
        return false;
    }

    int reviveHealAmount(const Character& owner) const override {
        return std::max(1, static_cast<int>(owner.max_hp * (kFairyPotionParams.percent / 100.0f)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_FAIRY_POTION() {
    return std::make_shared<FairyPotion>();
}
