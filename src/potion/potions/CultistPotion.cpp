#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class CultistPotion final : public AbstractPotion {
public:
    CultistPotion() : AbstractPotion(PotionId::CULTIST_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::RITUAL, kCultistPotionParams.ritual)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_CULTIST_POTION() {
    return std::make_shared<CultistPotion>();
}
