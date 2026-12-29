#include "src/potion/AbstractPotion.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class ExplosivePotion final : public AbstractPotion {
public:
    ExplosivePotion() : AbstractPotion(PotionId::EXPLOSIVE_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (const auto& m : combat.monsters) {
            if (!m->isDead()) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    combat.player, m, kExplosivePotionParams.damage, DamageType::THORNS));
            }
        }
    }
};

std::shared_ptr<AbstractPotion> makePotion_EXPLOSIVE_POTION() {
    return std::make_shared<ExplosivePotion>();
}
