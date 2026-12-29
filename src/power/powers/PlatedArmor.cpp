#include "src/power/AbstractPower.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"

class PlatedArmorPower final : public AbstractPower {
public:
    explicit PlatedArmorPower(int amount) : AbstractPower(PowerId::PLATED_ARMOR, amount) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();

        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                if (context == owner.get()) {
                    eng.actionManager.addAction(
                        std::make_unique<GainBlockAction>(owner, self->getAmount()));
                }
                return true;
            });

        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != owner.get()) {
                    return true;
                }
                // 与原版一致：仅受到来自其他角色的 ATTACK 实际掉血时掉层，HP_LOSS/THORNS 不掉层
                if (ctx->info.source && ctx->info.source != owner.get() && ctx->info.type == DamageType::ATTACK) {
                    eng.actionManager.addAction(
                        std::make_unique<ReducePowerAction>(owner, self, 1));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractPower> makePower_PLATED_ARMOR(int amount) {
    return std::make_shared<PlatedArmorPower>(amount);
}
