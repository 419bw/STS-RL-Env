#include "src/potion/AbstractPotion.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class EnergyPotion final : public AbstractPotion {
public:
    EnergyPotion() : AbstractPotion(PotionId::ENERGY_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<GainEnergyAction>(
            engine.combatState->player, kEnergyPotionParams.energy));
    }
};

std::shared_ptr<AbstractPotion> makePotion_ENERGY_POTION() {
    return std::make_shared<EnergyPotion>();
}
