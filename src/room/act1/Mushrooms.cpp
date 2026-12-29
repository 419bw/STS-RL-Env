#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <random>

class MushroomsEvent final : public AbstractEvent {
public:
    MushroomsEvent() : AbstractEvent(EventId::MUSHROOMS) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Stomp (Fight)", true},
            {1, "Eat (Heal, Parasite)", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kMushroomsParams;
        if (optionIndex == 0) {
            RewardContext bonus;
            bonus.gold = std::uniform_int_distribution<int>(p.goldMin, p.goldMax)(run.rng.miscRng);
            if (!run.player->hasRelic(getRelicDef(RelicId::ODD_MUSHROOM).name)) {
                bonus.relic = RelicId::ODD_MUSHROOM;
            }
            bonus.eliteCardReward = false;
            run.eventCtx.reset();
            return {RunPhase::COMBAT, EncounterId::THE_MUSHROOM_LAIR, bonus};
        }
        int healAmount = static_cast<int>(run.player->max_hp * p.healPct);
        RunActions::healOutOfCombat(engine, healAmount);
        RunActions::addCardToMasterDeck(engine, createCard(CardId::PARASITE));
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_MUSHROOMS() {
    return std::make_shared<MushroomsEvent>();
}
