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
            RunActions::healOutOfCombat(engine, run.player->max_hp / p.healDivisor);
        } else if (optionIndex == 1) {
            RunActions::increaseMaxHp(engine, p.maxHpGain);
        } else {
            // 对齐原版：先获得诅咒 Regret 再给遗物，因此箱子开出御守不会抵消本次诅咒
            RunActions::addCardToMasterDeck(engine, createCard(CardId::REGRET));
            EventSystem::grantRandomUnownedRelic(engine, RelicRarity::COMMON);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_BIG_FISH() {
    return std::make_shared<BigFishEvent>();
}
