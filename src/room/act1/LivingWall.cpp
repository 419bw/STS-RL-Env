#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class LivingWallEvent final : public AbstractEvent {
public:
    LivingWallEvent() : AbstractEvent(EventId::LIVING_WALL) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        bool hasCard = !run.masterDeck.empty();
        bool hasUpgradeable = !RunActions::getUpgradeableDeckIndices(run).empty();
        ctx.options = {
            {0, "Forget (Remove)", hasCard},
            {1, "Change (Transform)", hasCard},
            {2, "Grow (Upgrade)", hasUpgradeable},
        };
        if (!hasCard && !hasUpgradeable) {
            ctx.options.push_back({3, "Leave", true});
        }
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        if (optionIndex == 1) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::TRANSFORM);
        if (optionIndex == 2) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::UPGRADE);
        return EventSystem::finishEvent(*engine.runState);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_LIVING_WALL() {
    return std::make_shared<LivingWallEvent>();
}
