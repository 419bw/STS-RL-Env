#include "src/relic/AbstractRelic.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class SelfFormingClayRelic final : public AbstractRelic {
public:
    // 铁甲卡池暂无其他下回合格挡来源，暂用 counter 存待结算格挡；若 RL 观测或猎手卡池需要复用则改为 PowerId::NEXT_TURN_BLOCK
    SelfFormingClayRelic() : AbstractRelic(RelicId::SELF_FORMING_CLAY) {
        counter = 0;
    }

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine&, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                self->counter = 0;
                return true;
            });

        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target == self->getOwner() && eng.combatState && !eng.combatState->isPlayerDead) {
                    self->counter += kSelfFormingClayParams.block;
                }
                return true;
            });

        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner() && self->counter > 0) {
                    int blockAmt = self->counter;
                    self->counter = 0;
                    eng.actionManager.addAction(std::make_unique<GainBlockAction>(
                        eng.combatState->player, blockAmt));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_SELF_FORMING_CLAY() {
    return std::make_shared<SelfFormingClayRelic>();
}
