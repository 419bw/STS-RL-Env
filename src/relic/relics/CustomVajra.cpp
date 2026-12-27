#include "src/relic/AbstractRelic.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/card/AbstractCard.h"
#include "src/utils/Logger.h"

class CustomVajraRelic final : public AbstractRelic {
public:
    CustomVajraRelic() : AbstractRelic(RelicId::CUSTOM_VAJRA) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }

                AbstractCard* playedCard = static_cast<AbstractCard*>(context);
                if (playedCard->type == CardType::ATTACK) {
                    STS_LOG(*eng.combatState, "[" << self->name << "] 触发！这是一张攻击牌，产生额外效果。\n");
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CUSTOM_VAJRA() {
    return std::make_shared<CustomVajraRelic>();
}
