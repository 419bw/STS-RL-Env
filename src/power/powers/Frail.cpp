#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"

class FrailPower final : public AbstractPower {
public:
    explicit FrailPower(int amount) : AbstractPower(PowerId::FRAIL, amount) {}

    float atBlockFinalGive(float block) override {
        if (getAmount() <= 0) return block;
        return block * kFrailParams.multiplier;
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_ROUND_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (self->isJustApplied()) {
                    self->setJustApplied(false);
                    return true;
                }
                if (self->getAmount() == 0) {
                    eng.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                } else {
                    eng.actionManager.addAction(std::make_unique<ReducePowerAction>(self->getOwner(), self, 1));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_FRAIL(int amount) {
    return std::make_shared<FrailPower>(amount);
}
