#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class RegenPotion final : public AbstractPotion {
public:
    RegenPotion() : AbstractPotion(PotionId::REGEN_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::REGEN, kRegenPotionParams.regen)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_REGEN_POTION() {
    return std::make_shared<RegenPotion>();
}
