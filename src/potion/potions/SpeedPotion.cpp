#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class SpeedPotion final : public AbstractPotion {
public:
    SpeedPotion() : AbstractPotion(PotionId::SPEED_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        int amount = kSpeedPotionParams.agility;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::AGILITY, amount)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::LOSE_AGILITY, amount)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_SPEED_POTION() {
    return std::make_shared<SpeedPotion>();
}
