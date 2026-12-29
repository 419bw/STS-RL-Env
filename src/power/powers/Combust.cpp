#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class CombustPower final : public AbstractPower {
    int hpLoss_ = 1;
public:
    explicit CombustPower(int amount) : AbstractPower(PowerId::COMBUST, amount) {}

    void stackPower(int stackAmount) override {
        AbstractPower::stackPower(stackAmount);
        ++hpLoss_;
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context != owner.get()) return true;
                auto* combust = static_cast<CombustPower*>(self.get());
                eng.actionManager.addAction(std::make_unique<LoseHpAction>(owner, combust->hpLoss_, owner));
                for (const auto& m : eng.combatState->monsters) {
                    if (!m->isDead()) {
                        eng.actionManager.addAction(std::make_unique<DamageAction>(
                            owner, m, self->getAmount(), DamageType::THORNS));
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_COMBUST(int amount) {
    return std::make_shared<CombustPower>(amount);
}
