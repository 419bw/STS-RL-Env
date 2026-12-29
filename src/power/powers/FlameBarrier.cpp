#include "src/power/AbstractPower.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class FlameBarrierPower final : public AbstractPower {
public:
    explicit FlameBarrierPower(int amount) : AbstractPower(PowerId::FLAME_BARRIER, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_ATTACKED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != owner.get() || !ctx->info.source || ctx->info.source == owner.get()) {
                    return true;
                }
                eng.actionManager.addActionToFront(std::make_unique<DamageAction>(
                    owner, ctx->info.source->shared_from_this(), self->getAmount(), DamageType::THORNS));
                return true;
            });

        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner().get()) {
                    eng.actionManager.addAction(
                        std::make_unique<RemoveSpecificPowerAction>(self->getOwner(), self));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_FLAME_BARRIER(int amount) {
    return std::make_shared<FlameBarrierPower>(amount);
}
