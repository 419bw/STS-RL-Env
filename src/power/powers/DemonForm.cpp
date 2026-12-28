#include "src/power/AbstractPower.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class DemonFormPower final : public AbstractPower {
public:
    explicit DemonFormPower(int amount) : AbstractPower(PowerId::DEMON_FORM, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (!owner || owner->isDead()) return false;
                if (context == owner.get()) {
                    eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        owner, owner, createPower(PowerId::STRENGTH, self->getAmount())));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_DEMON_FORM(int amount) {
    return std::make_shared<DemonFormPower>(amount);
}
