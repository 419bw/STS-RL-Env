#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include <algorithm>
#include <array>
#include <random>
#include <vector>

class FaceTraderEvent final : public AbstractEvent {
public:
    FaceTraderEvent() : AbstractEvent(EventId::FACE_TRADER) {}

    void onEnter(RunState&, EventContext& ctx) override {
        ctx.options = {
            {0, "Touch (Lose HP, Gain Gold)", true},
            {1, "Trade (Random Face Relic)", true},
            {2, "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& p = kFaceTraderParams;
        if (optionIndex == 0) {
            int dmg = std::max(1, run.player->max_hp / p.hpLossDivisor);
            int gold = EventSystem::isUnfavorableEvents(run) ? p.goldAsc15 : p.goldAsc0;
            if (!EventSystem::loseHpAndSurvived(engine, dmg)) {
                return {RunPhase::RUN_OVER, std::nullopt, std::nullopt};
            }
            RunActions::gainGold(engine, gold);
        } else if (optionIndex == 1) {
            constexpr std::array<RelicId, 5> kFaces = {
                RelicId::CULTIST_MASK,
                RelicId::FACE_OF_CLERIC,
                RelicId::GREMLIN_MASK,
                RelicId::NLOTHS_MASK,
                RelicId::SSSERPENT_HEAD,
            };
            std::vector<RelicId> pool;
            for (RelicId id : kFaces) {
                if (!run.player->hasRelic(getRelicDef(id).name)) {
                    pool.push_back(id);
                }
            }
            if (!pool.empty()) {
                size_t pick = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(run.rng.miscRng);
                RunActions::grantRelic(engine, createRelic(pool[pick]));
            }
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_FACE_TRADER() {
    return std::make_shared<FaceTraderEvent>();
}
