#include "src/relic/AbstractRelic.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/card/AbstractCard.h"
#include "src/utils/Logger.h"

class ChemicalXRelic final : public AbstractRelic {
public:
    ChemicalXRelic() : AbstractRelic(RelicId::CHEMICAL_X) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) {
                    return false;
                }

                AbstractCard* playingCard = static_cast<AbstractCard*>(context);
                if (playingCard->cost == -1) {
                    playingCard->energyOnUse += kChemicalXParams.bonusEnergy;
                    STS_LOG(*eng.combatState, "[" << self->name << "] 触发！为 X 费牌注入额外能量。当前实际释放能量: "
                            << playingCard->energyOnUse << "\n");
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_CHEMICAL_X() {
    return std::make_shared<ChemicalXRelic>();
}
