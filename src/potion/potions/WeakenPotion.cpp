#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class WeakenPotion final : public AbstractPotion {
public:
    WeakenPotion() : AbstractPotion(PotionId::WEAKEN_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        if (!target) return;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target,
            createPower(PowerId::WEAK, kWeakenPotionParams.weak)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_WEAKEN_POTION() {
    return std::make_shared<WeakenPotion>();
}
