#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class AngryPower final : public AbstractPower {
public:
    explicit AngryPower(int amount) : AbstractPower(PowerId::ANGRY, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        // 原版 AngryPower.onAttacked 检查扣甲后 damageAmount > 0，对应 ON_UNBLOCKED_DAMAGE_TAKEN
        engine.eventBus.subscribe(EventType::ON_UNBLOCKED_DAMAGE_TAKEN,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != owner.get() || ctx->info.source == nullptr) {
                    return true;
                }
                if (ctx->info.type == DamageType::HP_LOSS || ctx->info.type == DamageType::THORNS) {
                    return true;
                }
                if (ctx->info.amount > 0) {
                    eng.actionManager.addActionToFront(std::make_unique<ApplyPowerAction>(
                        owner, owner, createPower(PowerId::STRENGTH, self->getAmount())));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_ANGRY(int amount) {
    return std::make_shared<AngryPower>(amount);
}
