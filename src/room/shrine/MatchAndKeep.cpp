#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"
#include <algorithm>
#include <random>
#include <string>

namespace {

CardId pickRandomFromPool(const std::vector<CardId>& pool, std::mt19937& rng) {
    if (pool.empty()) return CardId::UNKNOWN;
    return pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng)];
}

void pushPair(std::vector<CardId>& board, CardId id) {
    if (id == CardId::UNKNOWN) return;
    board.push_back(id);
    board.push_back(id);
}

}  // namespace

class MatchAndKeepEvent final : public AbstractEvent {
public:
    MatchAndKeepEvent() : AbstractEvent(EventId::MATCH_AND_KEEP) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        CardColor color = getCharacterDef(run.characterId).color;
        auto& rng = run.rng.cardRng;

        pushPair(ctx.matchBoard, pickRandomFromPool(RewardSystem::collectRewardPool(color, CardRarity::RARE), rng));
        pushPair(ctx.matchBoard, pickRandomFromPool(RewardSystem::collectRewardPool(color, CardRarity::UNCOMMON), rng));
        pushPair(ctx.matchBoard, pickRandomFromPool(RewardSystem::collectRewardPool(color, CardRarity::COMMON), rng));

        auto cursePool = RewardSystem::collectRewardPool(CardColor::CURSE, CardRarity::CURSE);
        if (EventSystem::isUnfavorableEvents(run)) {
            // 对齐原版 GremlinMatchGame：Asc15+ 独立抽两次诅咒，允许出现两对相同诅咒
            pushPair(ctx.matchBoard, pickRandomFromPool(cursePool, rng));
        } else {
            auto colorlessUncommon = RewardSystem::collectRewardPool(CardColor::COLORLESS, CardRarity::UNCOMMON);
            // 临时回退：原版无此逻辑，暂因 data/cards/colorless/ 缺无色 UNCOMMON 牌而回退职业罕见池，补齐后可移除
            CardId fourth = colorlessUncommon.empty()
                ? pickRandomFromPool(RewardSystem::collectRewardPool(color, CardRarity::UNCOMMON), rng)
                : pickRandomFromPool(colorlessUncommon, rng);
            pushPair(ctx.matchBoard, fourth);
        }
        pushPair(ctx.matchBoard, pickRandomFromPool(cursePool, rng));
        // 对齐原版 getStartCardForEvent()（TODO: 新增第 2 个角色时将 event_start_card 迁入 data/characters/*.json）
        pushPair(ctx.matchBoard, CardId::BASH);

        std::shuffle(ctx.matchBoard.begin(), ctx.matchBoard.end(), run.rng.miscRng);
        ctx.attempts = kMatchAndKeepParams.attempts;
        ctx.auxValue = -1;  // 第一张翻开的槽位索引，-1 表示等待翻第一张
        ctx.auxValue2 = 0;  // 已配对消除的槽位位掩码
        ctx.options.reserve(ctx.matchBoard.size());
        for (size_t i = 0; i < ctx.matchBoard.size(); ++i) {
            ctx.options.push_back({static_cast<int>(i), "Flip Card " + std::to_string(i), true});
        }
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        auto& run = *engine.runState;
        auto& ctx = *run.eventCtx;
        if (ctx.auxValue == -1) {
            ctx.auxValue = optionIndex;
            ctx.options[static_cast<size_t>(optionIndex)].enabled = false;
            return {RunPhase::EVENT, std::nullopt, std::nullopt};
        }

        int first = ctx.auxValue;
        int second = optionIndex;
        ctx.auxValue = -1;

        if (ctx.matchBoard[static_cast<size_t>(first)] == ctx.matchBoard[static_cast<size_t>(second)]) {
            ctx.auxValue2 |= (1 << first) | (1 << second);
            ctx.options[static_cast<size_t>(second)].enabled = false;
            RunActions::addCardToMasterDeck(engine, createCard(ctx.matchBoard[static_cast<size_t>(first)]));
        } else {
            ctx.options[static_cast<size_t>(first)].enabled = true;
        }

        ctx.attempts -= 1;
        int allMatchedMask = (1 << static_cast<int>(ctx.matchBoard.size())) - 1;
        if (ctx.attempts <= 0 || ctx.auxValue2 == allMatchedMask) {
            return EventSystem::finishEvent(run);
        }
        return {RunPhase::EVENT, std::nullopt, std::nullopt};
    }
};

std::shared_ptr<AbstractEvent> makeEvent_MATCH_AND_KEEP() {
    return std::make_shared<MatchAndKeepEvent>();
}
