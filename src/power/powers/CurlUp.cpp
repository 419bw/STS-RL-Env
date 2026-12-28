#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/Actions.h"

class CurlUpPower final : public AbstractPower {
public:
    explicit CurlUpPower(int amount) : AbstractPower(PowerId::CURL_UP, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        auto triggered = std::make_shared<bool>(false);

        // ON_UNBLOCKED_DAMAGE_TAKEN 在扣甲扣血后发布，amount 为破甲后伤害
        engine.eventBus.subscribe(EventType::ON_UNBLOCKED_DAMAGE_TAKEN,
            [weakSelf, triggered](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (*triggered) return true;

                auto* ctx = static_cast<DamageContext*>(context);
                auto owner = self->getOwner();
                if (ctx->target != owner.get() || ctx->info.type != DamageType::ATTACK) {
                    return true;
                }
                if (ctx->info.amount > 0 && owner->current_hp > 0) {
                    *triggered = true;
                    eng.actionManager.addAction(std::make_unique<GainBlockAction>(owner, self->getAmount()));
                    eng.actionManager.addAction(std::make_unique<RemoveSpecificPowerAction>(owner, self));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_CURL_UP(int amount) {
    return std::make_shared<CurlUpPower>(amount);
}
