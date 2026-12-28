#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class BigFishEvent final : public AbstractEvent {
public:
    BigFishEvent() : AbstractEvent(EventId::BIG_FISH) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Banana (Heal)", true},
            {1, "Donut (+Max HP)", true},
            {2, "Box (Relic, Regret)", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kBigFishParams;
        if (optionIndex == 0) {
            run.player->heal(run.player->max_hp / p.healDivisor);
        } else if (optionIndex == 1) {
            run.player->max_hp += p.maxHpGain;
            run.player->current_hp += p.maxHpGain;
        } else {
            EventSystem::grantRandomUnownedRelic(engine, RelicRarity::COMMON);
            RunActions::addCardToMasterDeck(engine, createCard(CardId::REGRET));
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_BIG_FISH() {
    return std::make_shared<BigFishEvent>();
}
