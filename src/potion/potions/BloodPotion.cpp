#include "src/potion/AbstractPotion.h"
#include "src/action/CombatActions.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"

class BloodPotion final : public AbstractPotion {
public:
    BloodPotion() : AbstractPotion(PotionId::BLOOD_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        int amount = static_cast<int>(player->max_hp * (kBloodPotionParams.healPercent / 100.0f));
        engine.actionManager.addAction(std::make_unique<HealAction>(player, amount));
    }

    bool canUseOutOfCombat() const override { return true; }

    void useOutOfCombat(GameEngine& engine) override {
        int amount = static_cast<int>(engine.runState->player->max_hp * (kBloodPotionParams.healPercent / 100.0f));
        RunActions::healOutOfCombat(engine, amount);
    }
};

std::shared_ptr<AbstractPotion> makePotion_BLOOD_POTION() {
    return std::make_shared<BloodPotion>();
}
