#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class BronzeScalesRelic final : public AbstractRelic {
public:
    BronzeScalesRelic() : AbstractRelic(RelicId::BRONZE_SCALES) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto player = eng.combatState->player;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    player, player, createPower(PowerId::THORNS, kBronzeScalesParams.thorns)));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_BRONZE_SCALES() {
    return std::make_shared<BronzeScalesRelic>();
}
