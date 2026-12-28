#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include <algorithm>

class GoldenIdolEvent final : public AbstractEvent {
public:
    GoldenIdolEvent() : AbstractEvent(EventId::GOLDEN_IDOL_EVENT) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kGoldenIdolEventParams;
        float dmgPct = (run.ascensionLevel >= 15) ? p.damagePctAsc15 : p.damagePctAsc0;
        float maxHpPct = (run.ascensionLevel >= 15) ? p.maxHpLossPctAsc15 : p.maxHpLossPctAsc0;
        ctx.auxValue = static_cast<int>(run.player->max_hp * dmgPct);
        ctx.auxValue2 = std::max(1, static_cast<int>(run.player->max_hp * maxHpPct));
        ctx.options = {
            {0, "Take", true},
            {1, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        auto& ctx = *run.eventCtx;
        if (ctx.stage == 0) {
            if (optionIndex == 1) {
                return EventSystem::finishEvent(run);
            }
            if (!run.player->hasRelic(getRelicDef(RelicId::GOLDEN_IDOL).name)) {
                auto relic = createRelic(RelicId::GOLDEN_IDOL);
                if (relic) {
                    run.player->addRelic(relic, engine);
                }
            }
            ctx.stage = 1;
            ctx.options = {
                {0, "Outrun (Injury)", true},
                {1, "Smash (Damage)", true},
                {2, "Hide (-Max HP)", true},
            };
            return {RunPhase::EVENT, std::nullopt, std::nullopt};
        }

        if (optionIndex == 0) {
            RunActions::addCardToMasterDeck(engine, createCard(CardId::INJURY));
        } else if (optionIndex == 1) {
            RunActions::loseHpOutOfCombat(engine, ctx.auxValue);
            if (run.player->current_hp <= 0) {
                run.eventCtx.reset();
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
        } else {
            run.player->decreaseMaxHp(ctx.auxValue2);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_GOLDEN_IDOL_EVENT() {
    return std::make_shared<GoldenIdolEvent>();
}
