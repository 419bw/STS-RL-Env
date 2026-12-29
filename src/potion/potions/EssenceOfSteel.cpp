#include "src/potion/AbstractPotion.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class EssenceOfSteel final : public AbstractPotion {
public:
    EssenceOfSteel() : AbstractPotion(PotionId::ESSENCE_OF_STEEL) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::PLATED_ARMOR, kEssenceOfSteelParams.platedArmor)));
    }
};

std::shared_ptr<AbstractPotion> makePotion_ESSENCE_OF_STEEL() {
    return std::make_shared<EssenceOfSteel>();
}
