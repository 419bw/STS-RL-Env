#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class BrimstoneRelic final : public AbstractRelic {
public:
    BrimstoneRelic() : AbstractRelic(RelicId::BRIMSTONE) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context != self->getOwner()) return true;
                auto& combat = *eng.combatState;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    combat.player, combat.player,
                    createPower(PowerId::STRENGTH, kBrimstoneParams.playerStrength)));
                for (const auto& m : combat.monsters) {
                    if (!m->isDead()) {
                        eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                            combat.player, m,
                            createPower(PowerId::STRENGTH, kBrimstoneParams.enemyStrength)));
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_BRIMSTONE() {
    return std::make_shared<BrimstoneRelic>();
}
