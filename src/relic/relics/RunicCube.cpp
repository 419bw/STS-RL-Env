#include "src/relic/AbstractRelic.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class RunicCubeRelic final : public AbstractRelic {
public:
    RunicCubeRelic() : AbstractRelic(RelicId::RUNIC_CUBE) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target == self->getOwner() && eng.combatState && !eng.combatState->isPlayerDead) {
                    eng.actionManager.addAction(std::make_unique<DrawCardsAction>(
                        kRunicCubeParams.draw));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_RUNIC_CUBE() {
    return std::make_shared<RunicCubeRelic>();
}
