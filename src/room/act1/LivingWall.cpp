#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/room/EventSystem.h"

class LivingWallEvent final : public AbstractEvent {
public:
    LivingWallEvent() : AbstractEvent(EventId::LIVING_WALL) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.options = {
            {0, "Forget (Remove)", !run.masterDeck.empty()},
            {1, "Change (Transform)", !run.masterDeck.empty()},
            {2, "Grow (Upgrade)", !RunActions::getUpgradeableDeckIndices(run).empty()},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        if (optionIndex == 1) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::TRANSFORM);
        return EventSystem::startDeckSelect(engine, DeckSelectPurpose::UPGRADE);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_LIVING_WALL() {
    return std::make_shared<LivingWallEvent>();
}
