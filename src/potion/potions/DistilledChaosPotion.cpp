#include "src/potion/AbstractPotion.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class DistilledChaosPotion final : public AbstractPotion {
public:
    DistilledChaosPotion() : AbstractPotion(PotionId::DISTILLED_CHAOS_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        for (int i = 0; i < kDistilledChaosPotionParams.cards; ++i) {
            engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        }
    }
};

std::shared_ptr<AbstractPotion> makePotion_DISTILLED_CHAOS_POTION() {
    return std::make_shared<DistilledChaosPotion>();
}
