#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class SteroidPotion final : public AbstractPotion {
public:
    SteroidPotion() : AbstractPotion(PotionId::STEROID_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        int amount = kSteroidPotionParams.strength;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::STRENGTH, amount)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::LOSE_STRENGTH, amount)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_STEROID_POTION() {
    return std::make_shared<SteroidPotion>();
}
