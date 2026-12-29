#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class FeelNoPainPower final : public AbstractPower {
public:
    explicit FeelNoPainPower(int amount) : AbstractPower(PowerId::FEEL_NO_PAIN, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                eng.actionManager.addAction(std::make_unique<GainBlockAction>(
                    self->getOwner(), self->getAmount()));
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_FEEL_NO_PAIN(int amount) {
    return std::make_shared<FeelNoPainPower>(amount);
}
