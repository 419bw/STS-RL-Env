#include "src/relic/AbstractRelic.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/utils/Logger.h"

class BurningBloodRelic final : public AbstractRelic {
public:
    BurningBloodRelic() : AbstractRelic(RelicId::BURNING_BLOOD) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }
                if (!eng.combatState || !eng.combatState->player || eng.combatState->isPlayerDead) {
                    return true;
                }
                // 对齐原版 BurningBlood.onVictory()：仅当玩家存活时通过 HealAction 回复 6 点生命（走 HealAmountQuery）
                if (eng.combatState->player->current_hp > 0) {
                    eng.actionManager.addAction(std::make_unique<HealAction>(
                        eng.combatState->player, kBurningBloodParams.healAmount));
                    STS_LOG(*eng.combatState, "[" << self->name << "] 触发！战斗结束回复 "
                            << kBurningBloodParams.healAmount << " 点生命。\n");
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_BURNING_BLOOD() {
    return std::make_shared<BurningBloodRelic>();
}
