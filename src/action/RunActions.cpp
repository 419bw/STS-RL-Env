#include "src/action/RunActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/system/RewardSystem.h"
#include <algorithm>
#include <cmath>

namespace {

bool isCardUpgradeable(const std::shared_ptr<AbstractCard>& card) {
    return card && !card->upgraded && card->type != CardType::STATUS && card->type != CardType::CURSE;
}

}  // namespace

void RunActions::gainGold(GameEngine& engine, int amount) {
    if (!engine.runState || amount <= 0) return;
    // 未来接入灵体外质/黄金神像时，在此通过查询拦截 amount
    engine.runState->gold += amount;
}

void RunActions::addCardToMasterDeck(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    if (!engine.runState || !card) return;
    // 未来接入三蛋/陶瓷小鱼/御守/黑石护符时，在此统一拦截与广播 ON_CARD_OBTAINED
    engine.runState->masterDeck.push_back(std::move(card));
}

int RunActions::loseHpOutOfCombat(GameEngine& engine, int amount) {
    if (!engine.runState || !engine.runState->player || amount <= 0) return 0;
    auto& run = *engine.runState;
    int actual = run.player->loseHp(amount);
    if (run.player->current_hp <= 0) {
        // 未来接入蜥蜴尾巴/瓶中精灵时，在此先判复活再置 RUN_OVER
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = false;
    }
    return actual;
}

bool RunActions::claimGold(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD || !engine.runState->rewardCtx) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (ctx.goldClaimed || ctx.gold <= 0) return false;
    ctx.goldClaimed = true;
    gainGold(engine, ctx.gold);
    return true;
}

bool RunActions::pickRewardCard(GameEngine& engine, int index) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD || !engine.runState->rewardCtx) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (ctx.cardClaimed) return false;
    if (index == -1) {
        ctx.cardClaimed = true;
        return true;
    }
    if (index < 0 || static_cast<size_t>(index) >= ctx.cardChoices.size()) {
        return false;
    }
    ctx.cardClaimed = true;
    addCardToMasterDeck(engine, std::move(ctx.cardChoices[static_cast<size_t>(index)]));
    return true;
}

bool RunActions::leaveReward(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD) {
        return false;
    }
    engine.runState->rewardCtx.reset();
    engine.runState->phase = RunPhase::MAP;
    return true;
}

std::vector<size_t> RunActions::getUpgradeableDeckIndices(const RunState& runState) {
    std::vector<size_t> indices;
    for (size_t i = 0; i < runState.masterDeck.size(); ++i) {
        if (isCardUpgradeable(runState.masterDeck[i])) {
            indices.push_back(i);
        }
    }
    return indices;
}

bool RunActions::restHeal(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REST || !engine.runState->player) {
        return false;
    }
    auto& run = *engine.runState;
    int healAmount = static_cast<int>(std::floor(run.player->max_hp * kEconomyConfig.restHealFraction));
    // 未来接入帝王枕头（+15）时，先经 RestHealQuery 修饰 healAmount，再走 player->heal（已含 HealAmountQuery）
    run.player->heal(healAmount);
    // 未来接入捕梦网/古茶具时，在此发布 ON_REST（只填 rewardCtx 或 counter，不改 phase）
    run.phase = run.rewardCtx.has_value() ? RunPhase::REWARD : RunPhase::MAP;
    return true;
}

bool RunActions::restUpgradeCard(GameEngine& engine, size_t deckIndex) {
    if (!engine.runState || engine.runState->phase != RunPhase::REST) {
        return false;
    }
    auto& run = *engine.runState;
    if (deckIndex >= run.masterDeck.size() || !isCardUpgradeable(run.masterDeck[deckIndex])) {
        return false;
    }
    run.masterDeck[deckIndex]->upgrade();
    run.phase = RunPhase::MAP;
    return true;
}

bool RunActions::openDeckSelect(GameEngine& engine,
                                DeckSelectPurpose purpose,
                                RunPhase returnPhase,
                                int minSelection,
                                int maxSelection) {
    if (!engine.runState || minSelection < 0 || maxSelection < minSelection || maxSelection == 0) {
        return false;
    }
    auto& run = *engine.runState;
    std::vector<size_t> candidates;
    if (purpose == DeckSelectPurpose::UPGRADE) {
        candidates = getUpgradeableDeckIndices(run);
    } else {
        candidates.reserve(run.masterDeck.size());
        for (size_t i = 0; i < run.masterDeck.size(); ++i) {
            if (run.masterDeck[i]) {
                candidates.push_back(i);
            }
        }
    }
    if (candidates.empty()) return false;

    int cap = static_cast<int>(candidates.size());
    DeckSelectContext ctx;
    ctx.purpose = purpose;
    ctx.returnPhase = returnPhase;
    ctx.candidateIndices = std::move(candidates);
    ctx.minSelection = std::min(minSelection, cap);
    ctx.maxSelection = std::min(maxSelection, cap);
    run.deckSelectCtx = std::move(ctx);
    run.phase = RunPhase::DECK_SELECT;
    return true;
}

bool RunActions::completeDeckSelect(GameEngine& engine, const std::vector<int>& choiceIndices) {
    if (!engine.runState || engine.runState->phase != RunPhase::DECK_SELECT ||
        !engine.runState->deckSelectCtx) {
        return false;
    }
    auto& run = *engine.runState;
    const auto ctx = *run.deckSelectCtx;
    int count = static_cast<int>(choiceIndices.size());
    if (count < ctx.minSelection || count > ctx.maxSelection) {
        return false;
    }

    std::vector<size_t> deckIndices;
    deckIndices.reserve(choiceIndices.size());
    for (size_t i = 0; i < choiceIndices.size(); ++i) {
        int cIdx = choiceIndices[i];
        if (cIdx < 0 || static_cast<size_t>(cIdx) >= ctx.candidateIndices.size()) {
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if (choiceIndices[j] == cIdx) {
                return false;
            }
        }
        deckIndices.push_back(ctx.candidateIndices[static_cast<size_t>(cIdx)]);
    }

    // 倒序处理以免删除元素时导致前序索引偏移
    std::sort(deckIndices.rbegin(), deckIndices.rend());
    for (size_t idx : deckIndices) {
        auto& card = run.masterDeck[idx];
        switch (ctx.purpose) {
            case DeckSelectPurpose::UPGRADE:
                card->upgrade();
                break;
            case DeckSelectPurpose::REMOVE:
                run.masterDeck.erase(run.masterDeck.begin() + static_cast<std::ptrdiff_t>(idx));
                break;
            case DeckSelectPurpose::TRANSFORM: {
                auto replacement = RewardSystem::pickTransformCard(run, *card);
                if (replacement) {
                    card = std::move(replacement);
                }
                break;
            }
        }
    }

    run.deckSelectCtx.reset();
    run.phase = ctx.returnPhase;
    return true;
}

bool RunActions::cancelDeckSelect(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::DECK_SELECT ||
        !engine.runState->deckSelectCtx) {
        return false;
    }
    auto& run = *engine.runState;
    if (run.deckSelectCtx->minSelection > 0) {
        return false;
    }
    RunPhase returnPhase = run.deckSelectCtx->returnPhase;
    run.deckSelectCtx.reset();
    run.phase = returnPhase;
    return true;
}
