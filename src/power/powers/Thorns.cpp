#include "src/power/AbstractPower.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/action/CombatActions.h"

class ThornsPower final : public AbstractPower {
public:
    explicit ThornsPower(int amount) : AbstractPower(PowerId::THORNS, amount) {}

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
    }
};

std::shared_ptr<AbstractPower> makePower_THORNS(int amount) {
    return std::make_shared<ThornsPower>(amount);
}
