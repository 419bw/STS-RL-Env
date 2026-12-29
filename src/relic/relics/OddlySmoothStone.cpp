#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class OddlySmoothStoneRelic final : public AbstractRelic {
public:
    OddlySmoothStoneRelic() : AbstractRelic(RelicId::ODDLY_SMOOTH_STONE) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto player = eng.combatState->player;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    player, player, createPower(PowerId::AGILITY, kOddlySmoothStoneParams.agility)));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_ODDLY_SMOOTH_STONE() {
    return std::make_shared<OddlySmoothStoneRelic>();
}
