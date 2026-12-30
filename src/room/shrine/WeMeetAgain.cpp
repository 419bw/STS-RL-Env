#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/potion/AbstractPotion.h"
#include "src/room/EventSystem.h"
#include <algorithm>
#include <random>
#include <vector>

class WeMeetAgainEvent final : public AbstractEvent {
public:
    WeMeetAgainEvent() : AbstractEvent(EventId::WE_MEET_AGAIN) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        const auto& p = kWeMeetAgainParams;

        // 存 PotionId 而非下标，避免 EVENT 阶段先喝/先丢其他药水导致紧凑数组前移错删
        int potionId = static_cast<int>(PotionId::NONE);
        if (!run.potions.empty()) {
            size_t pick =
                std::uniform_int_distribution<size_t>(0, run.potions.size() - 1)(run.rng.miscRng);
            potionId = static_cast<int>(run.potions[pick]->potionId);
        }

        int goldAmount = 0;
        if (run.gold >= p.goldMin) {
            int upper = std::min(p.goldMax, run.gold);
            goldAmount = std::uniform_int_distribution<int>(p.goldMin, upper)(run.rng.miscRng);
        }

        // 对齐原版 WeMeetAgain.getRandomNonBasicCard：排除 BASIC 稀有度与 CURSE 类型
        std::vector<int> cardCandidates;
        for (size_t i = 0; i < run.masterDeck.size(); ++i) {
            const auto& c = run.masterDeck[i];
            if (c && c->rarity != CardRarity::BASIC && c->type != CardType::CURSE) {
                cardCandidates.push_back(static_cast<int>(i));
            }
        }
        int cardIdx = -1;
        if (!cardCandidates.empty()) {
            size_t pick = std::uniform_int_distribution<size_t>(0, cardCandidates.size() - 1)(run.rng.miscRng);
            cardIdx = cardCandidates[pick];
        }

        ctx.auxValue = potionId;
        ctx.auxValue2 = goldAmount;
        ctx.auxValue3 = cardIdx;
        ctx.options = {
            {0, "Give Potion (Relic)", potionId != static_cast<int>(PotionId::NONE)},
            {1, "Give Gold (Relic)", goldAmount > 0},
            {2, "Give Card (Relic)", cardIdx >= 0},
            {3, "Attack / Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        const auto& ctx = *run.eventCtx;
        if (optionIndex == 0 && ctx.auxValue != static_cast<int>(PotionId::NONE)) {
            auto targetPotion = static_cast<PotionId>(ctx.auxValue);
            for (size_t i = 0; i < run.potions.size(); ++i) {
                if (run.potions[i] && run.potions[i]->potionId == targetPotion) {
                    RunActions::discardPotion(engine, i);
                    EventSystem::grantRandomUnownedRelic(engine);
                    break;
                }
            }
        } else if (optionIndex == 1 && ctx.auxValue2 > 0) {
            RunActions::loseGold(engine, ctx.auxValue2);
            EventSystem::grantRandomUnownedRelic(engine);
        } else if (optionIndex == 2 && ctx.auxValue3 >= 0) {
            RunActions::removeCardFromMasterDeck(engine, static_cast<size_t>(ctx.auxValue3));
            EventSystem::grantRandomUnownedRelic(engine);
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_WE_MEET_AGAIN() {
    return std::make_shared<WeMeetAgainEvent>();
}
