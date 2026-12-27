#include "src/potion/AbstractPotion.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class StrengthPotion final : public AbstractPotion {
public:
    StrengthPotion() : AbstractPotion(PotionId::STRENGTH_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player,
            engine.combatState->player,
            createPower(PowerId::STRENGTH, kStrengthPotionParams.strength)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_STRENGTH_POTION() {
    return std::make_shared<StrengthPotion>();
}
