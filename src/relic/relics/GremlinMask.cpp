#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class GremlinMaskRelic final : public AbstractRelic {
public:
    GremlinMaskRelic() : AbstractRelic(RelicId::GREMLIN_MASK) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto& combat = *eng.combatState;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    combat.player, combat.player,
                    createPower(PowerId::WEAK, kGremlinMaskParams.weak)));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_GREMLIN_MASK() {
    return std::make_shared<GremlinMaskRelic>();
}
