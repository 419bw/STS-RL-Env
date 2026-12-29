#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class FearPotion final : public AbstractPotion {
public:
    FearPotion() : AbstractPotion(PotionId::FEAR_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target,
            createPower(PowerId::VULNERABLE, kFearPotionParams.vulnerable)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_FEAR_POTION() {
    return std::make_shared<FearPotion>();
}
