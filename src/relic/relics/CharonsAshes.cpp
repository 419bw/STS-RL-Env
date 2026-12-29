#include "src/relic/AbstractRelic.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class CharonsAshesRelic final : public AbstractRelic {
public:
    CharonsAshesRelic() : AbstractRelic(RelicId::CHARONS_ASHES) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto& combat = *eng.combatState;
                for (const auto& m : combat.monsters) {
                    if (!m->isDead()) {
                        eng.actionManager.addAction(std::make_unique<DamageAction>(
                            combat.player, m, kCharonsAshesParams.damage, DamageType::THORNS));
                    }
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CHARONS_ASHES() {
    return std::make_shared<CharonsAshesRelic>();
}
