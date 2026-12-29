#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class LiquidBronze final : public AbstractPotion {
public:
    LiquidBronze() : AbstractPotion(PotionId::LIQUID_BRONZE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::THORNS, kLiquidBronzeParams.thorns)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_LIQUID_BRONZE() {
    return std::make_shared<LiquidBronze>();
}
