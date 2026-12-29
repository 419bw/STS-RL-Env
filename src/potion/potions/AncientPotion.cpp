#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class AncientPotion final : public AbstractPotion {
public:
    AncientPotion() : AbstractPotion(PotionId::ANCIENT_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::ARTIFACT, kAncientPotionParams.artifact)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_ANCIENT_POTION() {
    return std::make_shared<AncientPotion>();
}
