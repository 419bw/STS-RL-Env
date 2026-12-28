#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include <random>

class ScrapOozeEvent final : public AbstractEvent {
public:
    ScrapOozeEvent() : AbstractEvent(EventId::SCRAP_OOZE) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Reach Inside", true},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        if (optionIndex == 1) return EventSystem::finishEvent(run);
        auto& ctx = *run.eventCtx;
        const auto& p = kScrapOozeParams;
        int dmg = ((run.ascensionLevel >= 15) ? p.baseDamageAsc15 : p.baseDamageAsc0) + ctx.attempts;
        RunActions::loseHpOutOfCombat(engine, dmg);
        if (run.player->current_hp <= 0) {
            run.eventCtx.reset();
            return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
        }
        int chance = p.baseRelicChance + ctx.attempts * p.chanceStep;
        if (std::uniform_int_distribution<int>(0, 99)(run.rng.miscRng) < chance) {
            EventSystem::grantRandomUnownedRelic(engine, RelicRarity::COMMON);
            return EventSystem::finishEvent(run);
        }
        ctx.attempts += 1;
        return {RunPhase::EVENT, std::nullopt, std::nullopt};
    }
};

std::shared_ptr<AbstractEvent> makeEvent_SCRAP_OOZE() {
    return std::make_shared<ScrapOozeEvent>();
}
