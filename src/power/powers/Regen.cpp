#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"

class RegenPower final : public AbstractPower {
public:
    explicit RegenPower(int amount) : AbstractPower(PowerId::REGEN, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context == owner.get()) {
                    eng.actionManager.addAction(
                        std::make_unique<HealAction>(owner, self->getAmount()));
                    eng.actionManager.addAction(
                        std::make_unique<ReducePowerAction>(owner, self, 1));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_REGEN(int amount) {
    return std::make_shared<RegenPower>(amount);
}
