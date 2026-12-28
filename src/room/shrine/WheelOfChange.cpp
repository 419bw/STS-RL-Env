#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <cmath>
#include <random>

class WheelOfChangeEvent final : public AbstractEvent {
public:
    WheelOfChangeEvent() : AbstractEvent(EventId::WHEEL_OF_CHANGE) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Spin", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int) override {
        auto& run = *engine.runState;
        const auto& p = kWheelOfChangeParams;
        int outcome = std::uniform_int_distribution<int>(0, 5)(run.rng.miscRng);
        switch (outcome) {
            case 0:
                RunActions::gainGold(engine, p.goldAct1);
                return EventSystem::finishEvent(run);
            case 1:
                EventSystem::grantRandomUnownedRelic(engine, RelicRarity::COMMON);
                return EventSystem::finishEvent(run);
            case 2:
                run.player->heal(run.player->max_hp);
                return EventSystem::finishEvent(run);
            case 3:
                RunActions::addCardToMasterDeck(engine, createCard(CardId::DECAY));
                return EventSystem::finishEvent(run);
            case 4:
                return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
            default: {
                float pct = (run.ascensionLevel >= 15) ? p.hpLossPctAsc15 : p.hpLossPctAsc0;
                int dmg = static_cast<int>(std::round(run.player->max_hp * pct));
                RunActions::loseHpOutOfCombat(engine, dmg);
                if (run.player->current_hp <= 0) {
                    run.eventCtx.reset();
                    return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
                }
                return EventSystem::finishEvent(run);
            }
        }
    }
};

std::shared_ptr<AbstractEvent> makeEvent_WHEEL_OF_CHANGE() {
    return std::make_shared<WheelOfChangeEvent>();
}
