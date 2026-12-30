#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"

class AccursedBlacksmithEvent final : public AbstractEvent {
public:
    AccursedBlacksmithEvent() : AbstractEvent(EventId::ACCURSED_BLACKSMITH) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        bool hasUpgradeable = !RunActions::getUpgradeableDeckIndices(run).empty();
        ctx.options = {
            {0, "Forge (Upgrade a card)", hasUpgradeable},
            {1, "Rummage (Warped Tongs + Pain)", true},
            {2, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 0) {
            return EventSystem::startDeckSelect(engine, DeckSelectPurpose::UPGRADE);
        }
        if (optionIndex == 1) {
            RunActions::grantRelic(engine, createRelic(RelicId::WARPED_TONGS));
            RunActions::addCardToMasterDeck(engine, createCard(CardId::PAIN));
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_ACCURSED_BLACKSMITH() {
    return std::make_shared<AccursedBlacksmithEvent>();
}
