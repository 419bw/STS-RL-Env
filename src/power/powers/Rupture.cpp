#include "src/power/AbstractPower.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class RupturePower final : public AbstractPower {
public:
    explicit RupturePower(int amount) : AbstractPower(PowerId::RUPTURE, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target == owner.get()
                    && ctx->info.source == owner.get()
                    && ctx->info.amount > 0) {
                    eng.actionManager.addActionToFront(std::make_unique<ApplyPowerAction>(
                        owner, owner, createPower(PowerId::STRENGTH, self->getAmount())));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_RUPTURE(int amount) {
    return std::make_shared<RupturePower>(amount);
}
