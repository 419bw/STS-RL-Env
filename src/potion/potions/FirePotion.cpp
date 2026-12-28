#include "src/potion/AbstractPotion.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class FirePotion final : public AbstractPotion {
public:
    FirePotion() : AbstractPotion(PotionId::FIRE_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, target, kFirePotionParams.damage, DamageType::THORNS));
    }
};

std::shared_ptr<AbstractPotion> makePotion_FIRE_POTION() {
    return std::make_shared<FirePotion>();
}
