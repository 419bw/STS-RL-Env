#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"

class UpgradeShrineEvent final : public AbstractEvent {
public:
    UpgradeShrineEvent() : AbstractEvent(EventId::UPGRADE_SHRINE) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        ctx.options = {
            {0, "Upgrade", !RunActions::getUpgradeableDeckIndices(run).empty()},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) return EventSystem::startDeckSelect(engine, DeckSelectPurpose::UPGRADE);
        return EventSystem::finishEvent(*engine.runState);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_UPGRADE_SHRINE() {
    return std::make_shared<UpgradeShrineEvent>();
}
