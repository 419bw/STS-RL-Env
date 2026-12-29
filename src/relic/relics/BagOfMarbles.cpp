#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class BagOfMarblesRelic final : public AbstractRelic {
public:
    BagOfMarblesRelic() : AbstractRelic(RelicId::BAG_OF_MARBLES) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto& combat = *eng.combatState;
                for (const auto& m : combat.monsters) {
                    if (!m->isDead()) {
                        eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                            combat.player, m,
                            createPower(PowerId::VULNERABLE, kBagOfMarblesParams.vulnerable)));
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_BAG_OF_MARBLES() {
    return std::make_shared<BagOfMarblesRelic>();
}
