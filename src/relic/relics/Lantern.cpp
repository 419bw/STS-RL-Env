#include "src/relic/AbstractRelic.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class LanternRelic final : public AbstractRelic {
public:
    LanternRelic() : AbstractRelic(RelicId::LANTERN) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        // 挂在 ON_TURN_START(turnCount == 1) 而非 PHASE_BATTLE_START，避免被回合初 RechargeEnergyAction 覆盖
        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context == self->getOwner() && eng.combatState->turnCount == 1) {
                    eng.actionManager.addAction(std::make_unique<GainEnergyAction>(
                        eng.combatState->player, kLanternParams.energy));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_LANTERN() {
    return std::make_shared<LanternRelic>();
}
