#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/PowerActions.h"
#include "src/power/Powers.h"

class LoseAgilityPower final : public AbstractPower {
public:
    explicit LoseAgilityPower(int amount) : AbstractPower(PowerId::LOSE_AGILITY, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context == owner.get()) {
                    eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        owner, owner, createPower(PowerId::AGILITY, -self->getAmount())));
                    eng.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(owner, self));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_LOSE_AGILITY(int amount) {
    return std::make_shared<LoseAgilityPower>(amount);
}
