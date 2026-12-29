#include "src/relic/AbstractRelic.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"

class ThreadAndNeedleRelic final : public AbstractRelic {
public:
    ThreadAndNeedleRelic() : AbstractRelic(RelicId::THREAD_AND_NEEDLE) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_START,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto player = eng.combatState->player;
                eng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    player, player, createPower(PowerId::PLATED_ARMOR, kThreadAndNeedleParams.platedArmor)));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_THREAD_AND_NEEDLE() {
    return std::make_shared<ThreadAndNeedleRelic>();
}
