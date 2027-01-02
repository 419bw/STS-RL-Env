#include "src/potion/AbstractPotion.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/potion/Potions.h"
#include "src/system/RewardSystem.h"

class EntropicBrewPotion final : public AbstractPotion {
public:
    EntropicBrewPotion() : AbstractPotion(PotionId::ENTROPIC_BREW) {}

    bool canUseOutOfCombat() const override { return true; }

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        fillPotions(engine);
    }

    void useOutOfCombat(GameEngine& engine) override {
        fillPotions(engine);
    }

private:
    static void fillPotions(GameEngine& engine) {
        auto& run = *engine.runState;
        size_t maxSlots = static_cast<size_t>(RunActions::getMaxPotionSlots(run));
        while (run.potions.size() < maxSlots) {
            PotionId pid = RewardSystem::rollRandomPotion(run.rng.potionRng);
            if (pid == PotionId::NONE || !RunActions::obtainPotion(engine, createPotion(pid))) {
                break;
            }
        }
    }
};

std::shared_ptr<AbstractPotion> makePotion_ENTROPIC_BREW() {
    return std::make_shared<EntropicBrewPotion>();
}
