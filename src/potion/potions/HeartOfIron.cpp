#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class HeartOfIron final : public AbstractPotion {
public:
    HeartOfIron() : AbstractPotion(PotionId::HEART_OF_IRON) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::METALLICIZE, kHeartOfIronParams.metallicize)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_HEART_OF_IRON() {
    return std::make_shared<HeartOfIron>();
}
