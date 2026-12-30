#include "src/power/AbstractPower.h"
#include "src/action/Actions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class NoBlockPower final : public AbstractPower {
public:
    explicit NoBlockPower(int amount) : AbstractPower(PowerId::NO_BLOCK, amount) {}

    // 仅经 GainBlockAction::fromCard -> calculateFinalBlock 生效；遗物/药水/Power 裸格挡不受影响
    float atBlockFinalGive(float) override {
        return 0.0f;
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

std::shared_ptr<AbstractPower> makePower_NO_BLOCK(int amount) {
    return std::make_shared<NoBlockPower>(amount);
}
