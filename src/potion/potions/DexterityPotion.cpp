#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DexterityPotion final : public AbstractPotion {
public:
    DexterityPotion() : AbstractPotion(PotionId::DEXTERITY_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::AGILITY, kDexterityPotionParams.dexterity)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_DEXTERITY_POTION() {
    return std::make_shared<DexterityPotion>();
}
