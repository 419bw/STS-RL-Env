#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <string>

class GoldenShrineEvent final : public AbstractEvent {
public:
    GoldenShrineEvent() : AbstractEvent(EventId::GOLDEN_SHRINE) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Pray (+Gold)", true},
            {1, "Desecrate (+" + std::to_string(kGoldenShrineParams.desecrateGold) + " gold, Regret)", true},
            {2, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kGoldenShrineParams;
        if (optionIndex == 0) {
            RunActions::gainGold(engine, EventSystem::isUnfavorableEvents(run) ? p.prayGoldAsc15 : p.prayGoldAsc0);
        } else if (optionIndex == 1) {
            RunActions::gainGold(engine, p.desecrateGold);
            RunActions::addCardToMasterDeck(engine, createCard(CardId::REGRET));
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_GOLDEN_SHRINE() {
    return std::make_shared<GoldenShrineEvent>();
}
