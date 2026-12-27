#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class RitualPower final : public AbstractPower {
public:
    explicit RitualPower(int amount) : AbstractPower(PowerId::RITUAL, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        bool onPlayer = (getOwner() == engine.combatState->player);

        if (onPlayer) {
            engine.eventBus.subscribe(EventType::ON_TURN_END,
                [weakSelf](GameEngine& eng, void* context) -> bool {
                    auto self = weakSelf.lock();
                    if (!self) return false;
                    if (context == self->getOwner().get()) {
                        eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                            self->getOwner(), self->getOwner(),
                            createPower(PowerId::STRENGTH, self->getAmount())));
                    }
                    return true;
                });
        } else {
            // 原版怪物施放仪式当轮不加力量，从下一轮结束开始触发
            auto skipFirst = std::make_shared<bool>(true);
            engine.eventBus.subscribe(EventType::ON_ROUND_END,
                [weakSelf, skipFirst](GameEngine& eng, void*) -> bool {
                    auto self = weakSelf.lock();
                    if (!self) return false;
                    if (*skipFirst) {
                        *skipFirst = false;
                        return true;
                    }
                    eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        self->getOwner(), self->getOwner(),
                        createPower(PowerId::STRENGTH, self->getAmount())));
                    return true;
                });
        }
    }
};

std::shared_ptr<AbstractPower> makePower_RITUAL(int amount) {
    return std::make_shared<RitualPower>(amount);
}
