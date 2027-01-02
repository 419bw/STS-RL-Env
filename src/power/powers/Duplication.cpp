#include "src/power/AbstractPower.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class DuplicationPower final : public AbstractPower {
public:
    explicit DuplicationPower(int amount) : AbstractPower(PowerId::DUPLICATION, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<CardPlayedContext*>(context);
                if (ctx->afterPlay == CardAfterPlay::PURGE || self->getAmount() <= 0) {
                    return true;
                }
                ++ctx->replayCount;
                self->setAmount(self->getAmount() - 1);
                if (self->getAmount() <= 0) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                }
                return true;
            });

        engine.eventBus.subscribe(EventType::ON_ROUND_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (self->getAmount() == 0) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                } else {
                    eng.actionManager.addAction(
                        std::make_unique<ReducePowerAction>(self->getOwner(), self, 1));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_DUPLICATION(int amount) {
    return std::make_shared<DuplicationPower>(amount);
}
