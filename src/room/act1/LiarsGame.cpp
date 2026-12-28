#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class LiarsGameEvent final : public AbstractEvent {
public:
    LiarsGameEvent() : AbstractEvent(EventId::LIARS_GAME) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Agree (+Gold, Doubt)", true},
            {1, "Disagree", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 0) {
            const auto& p = kLiarsGameParams;
            RunActions::gainGold(engine, EventSystem::isUnfavorableEvents(run) ? p.goldAsc15 : p.goldAsc0);
            RunActions::addCardToMasterDeck(engine, createCard(CardId::DOUBT));
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_LIARS_GAME() {
    return std::make_shared<LiarsGameEvent>();
}
