#include "src/relic/AbstractRelic.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class OrichalcumRelic final : public AbstractRelic {
public:
    OrichalcumRelic() : AbstractRelic(RelicId::ORICHALCUM) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_END,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                // 需插队头（对齐原版 addToTop）：先于回合末手牌伤害（如 Burn）给甲，同时在所有 ON_TURN_END 回调中仍保持可与金属化/多层护甲叠加
                if (context == self->getOwner() && self->getOwner()->block == 0) {
                    eng.actionManager.addActionToFront(std::make_unique<GainBlockAction>(
                        eng.combatState->player, kOrichalcumParams.block));
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_ORICHALCUM() {
    return std::make_shared<OrichalcumRelic>();
}
