#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DuplicationPotion final : public AbstractPotion {
public:
    DuplicationPotion() : AbstractPotion(PotionId::DUPLICATION_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            target, target, createPower(PowerId::DUPLICATION, kDuplicationPotionParams.amount)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_DUPLICATION_POTION() {
    return std::make_shared<DuplicationPotion>();
}
