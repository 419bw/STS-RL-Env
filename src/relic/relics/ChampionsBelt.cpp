#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class ChampionsBeltRelic final : public AbstractRelic {
public:
    ChampionsBeltRelic() : AbstractRelic(RelicId::CHAMPIONS_BELT) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_POWER_APPLIED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<PowerContext*>(context);
                if (ctx->source == self->getOwner() &&
                    ctx->target != self->getOwner() &&
                    ctx->power->powerId == PowerId::VULNERABLE) {
                    eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                        eng.combatState->player,
                        ctx->target->shared_from_this(),
                        createPower(PowerId::WEAK, kChampionsBeltParams.weak)));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CHAMPIONS_BELT() {
    return std::make_shared<ChampionsBeltRelic>();
}
