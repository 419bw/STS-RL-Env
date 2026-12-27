#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/character/Character.h"
#include "src/core/Queries.h"

class WeakPower final : public AbstractPower {
public:
    explicit WeakPower(int amount) : AbstractPower(PowerId::WEAK, amount) {}

    float atDamageGive(float damage, DamageType type) override {
        if (type != DamageType::ATTACK || getAmount() <= 0) {
            return damage;
        }
        WeakMultiplierQuery query{getOwner().get(), nullptr, kWeakParams.multiplier};
        if (getOwner()) {
            getOwner()->processQuery(query);
        }
        return damage * query.multiplier;
    }

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_ROUND_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }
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

std::shared_ptr<AbstractPower> makePower_WEAK(int amount) {
    return std::make_shared<WeakPower>(amount);
}
