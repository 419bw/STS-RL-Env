#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class ClockworkSouvenirRelic final : public AbstractRelic {
public:
    ClockworkSouvenirRelic() : AbstractRelic(RelicId::CLOCKWORK_SOUVENIR) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto player = eng.combatState->player;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    player, player, createPower(PowerId::ARTIFACT, kClockworkSouvenirParams.artifact)));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CLOCKWORK_SOUVENIR() {
    return std::make_shared<ClockworkSouvenirRelic>();
}
