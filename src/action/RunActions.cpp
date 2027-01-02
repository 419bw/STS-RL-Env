#include "src/action/RunActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/potion/Potions.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"
#include "src/system/RewardSystem.h"
#include <algorithm>
#include <cmath>

namespace {

bool isCardUpgradeable(const std::shared_ptr<AbstractCard>& card) {
    return card && card->canUpgrade();
}

}  // namespace

void RunActions::gainGold(GameEngine& engine, int amount) {
    if (amount <= 0) return;
    // 当前仅单标量修饰；若后续需区分直接给金/奖励金币（黄金神像原版仅加成 RewardItem）或接入血腥神像/灵体外质，可升为 GoldGainQuery（含来源与取消位）+ 事后事件
    auto& run = *engine.runState;
    int finalAmount = amount;
    run.player->forEachRelic([&finalAmount](const auto& relic) {
        finalAmount = relic->modifyGoldGain(finalAmount);
    });
    run.gold += std::max(0, finalAmount);
}

bool RunActions::spendGold(GameEngine& engine, int amount) {
    if (amount < 0) return false;
    if (amount == 0) return true;
    auto& run = *engine.runState;
    if (run.gold < amount) return false;
    run.gold -= amount;
    // 未来接入 Maw Bank 等“商店消费触发”遗物时，在此发布事件
    return true;
}

int RunActions::loseGold(GameEngine& engine, int amount) {
    if (amount <= 0) return 0;
    auto& run = *engine.runState;
    int actual = std::min(run.gold, amount);
    run.gold -= actual;
    // 与 spendGold 分离：事件失金/付费不触发商店消费类遗物（如 Maw Bank）
    return actual;
}

void RunActions::addCardToMasterDeck(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    if (!card) return;
    // 未来接入三蛋/陶瓷小鱼/御守/黑石护符时，在此统一拦截与广播 ON_CARD_OBTAINED
    engine.runState->masterDeck.push_back(std::move(card));
}

void RunActions::removeCardFromMasterDeck(GameEngine& engine, size_t deckIndex) {
    auto& deck = engine.runState->masterDeck;
    if (deckIndex >= deck.size()) return;
    auto card = std::move(deck[deckIndex]);
    deck.erase(deck.begin() + static_cast<std::ptrdiff_t>(deckIndex));
    if (card) {
        card->onRemoveFromMasterDeck(engine);
    }
}

bool RunActions::upgradeCardInMasterDeck(GameEngine& engine, size_t deckIndex) {
    auto& deck = engine.runState->masterDeck;
    if (deckIndex >= deck.size() || !isCardUpgradeable(deck[deckIndex])) {
        return false;
    }
    deck[deckIndex]->upgrade();
    return true;
}

int RunActions::getMaxPotionSlots(const RunState& runState) {
    int asc = std::max(0, std::min(20, runState.ascensionLevel));
    // 未来接入 Potion Belt 时，在此累加槽位加成
    return kAscensionTable[asc].maxPotionSlots;
}

bool RunActions::obtainPotion(GameEngine& engine, std::shared_ptr<AbstractPotion> potion) {
    if (!potion) return false;
    auto& run = *engine.runState;
    // 未来接入 Sozu 时，在此拦截并返回 false
    size_t maxSlots = static_cast<size_t>(getMaxPotionSlots(run));
    if (run.potions.size() >= maxSlots) return false;
    run.potions.push_back(std::move(potion));
    return true;
}

int RunActions::healOutOfCombat(GameEngine& engine, int amount) {
    if (amount <= 0) return 0;
    return engine.runState->player->heal(amount);
}

void RunActions::clearTransientContexts(RunState& run) {
    run.rewardCtx.reset();
    run.pendingEventReward.reset();
    run.treasureCtx.reset();
    run.shopCtx.reset();
    run.eventCtx.reset();
    run.deckSelectCtx.reset();
}

int RunActions::loseHpOutOfCombat(GameEngine& engine, int amount) {
    if (amount <= 0) return 0;
    auto& run = *engine.runState;
    int actual = run.player->loseHp(amount);
    if (run.player->current_hp <= 0) {
        // 未来接入蜥蜴尾巴/瓶中精灵时，在此先判复活再置 RUN_OVER
        clearTransientContexts(run);
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = false;
    }
    return actual;
}

void RunActions::increaseMaxHp(GameEngine& engine, int amount) {
    if (amount <= 0) return;
    engine.runState->player->increaseMaxHp(amount);
}

void RunActions::decreaseMaxHp(GameEngine& engine, int amount) {
    if (amount <= 0) return;
    engine.runState->player->decreaseMaxHp(amount);
}

bool RunActions::grantRelic(GameEngine& engine, std::shared_ptr<AbstractRelic> relic) {
    if (!relic) return false;
    size_t id = static_cast<size_t>(relic->relicId);
    if (id > 0 && id <= kMaxRelicNumId) {
        engine.runState->seenRelics.set(id);
    }
    engine.runState->player->addRelic(relic, engine);
    return true;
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

bool RunActions::claimRelic(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD ||
        !engine.runState->rewardCtx || !engine.runState->player) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (ctx.relicClaimed || ctx.relic == RelicId::NONE) return false;
    ctx.relicClaimed = true;
    grantRelic(engine, createRelic(ctx.relic));
    return true;
}

bool RunActions::claimPotion(GameEngine& engine, size_t index) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD ||
        !engine.runState->rewardCtx) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (index >= ctx.potions.size()) return false;
    auto& slot = ctx.potions[index];
    if (slot.claimed || slot.potion == PotionId::NONE) return false;
    if (!obtainPotion(engine, createPotion(slot.potion))) {
        return false;
    }
    slot.claimed = true;
    return true;
}

bool RunActions::usePotionOutOfCombat(GameEngine& engine, size_t index) {
    if (!engine.runState || engine.combatState ||
        engine.runState->phase == RunPhase::RUN_OVER ||
        index >= engine.runState->potions.size()) {
        return false;
    }
    auto& potions = engine.runState->potions;
    auto potion = potions[index];
    if (!potion || !potion->canUseOutOfCombat()) return false;
    potions.erase(potions.begin() + static_cast<std::ptrdiff_t>(index));
    potion->useOutOfCombat(engine);
    return true;
}

bool RunActions::discardPotion(GameEngine& engine, size_t index) {
    if (!engine.runState || index >= engine.runState->potions.size()) {
        return false;
    }
    auto& potions = engine.runState->potions;
    potions.erase(potions.begin() + static_cast<std::ptrdiff_t>(index));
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

bool RunActions::openChest(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::TREASURE ||
        !engine.runState->treasureCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto& tCtx = *run.treasureCtx;
    if (tCtx.opened) return false;
    tCtx.opened = true;

    RewardContext rCtx;
    rCtx.gold = tCtx.gold;
    rCtx.relic = RewardSystem::pickUnownedRelic(run, tCtx.relicTier, {}, run.rng.treasureRng);
    rCtx.cardClaimed = true;
    run.player->forEachRelic([&rCtx](const auto& relic) {
        relic->onChestOpenAfter(rCtx);
    });
    run.treasureCtx.reset();
    if (rCtx.gold > 0 || rCtx.relic != RelicId::NONE) {
        run.rewardCtx = std::move(rCtx);
        run.phase = RunPhase::REWARD;
    } else {
        run.phase = RunPhase::MAP;
    }
    return true;
}

bool RunActions::leaveTreasure(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::TREASURE) {
        return false;
    }
    engine.runState->treasureCtx.reset();
    engine.runState->phase = RunPhase::MAP;
    return true;
}

bool RunActions::buyShopCard(GameEngine& engine, size_t index) {
    if (!engine.runState || engine.runState->phase != RunPhase::SHOP || !engine.runState->shopCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto& shop = *run.shopCtx;
    if (index >= shop.cards.size()) return false;
    auto& slot = shop.cards[index];
    if (slot.purchased || !slot.card || !spendGold(engine, slot.price)) return false;
    slot.purchased = true;
    addCardToMasterDeck(engine, std::move(slot.card));
    return true;
}

bool RunActions::buyShopRelic(GameEngine& engine, size_t index) {
    if (!engine.runState || engine.runState->phase != RunPhase::SHOP || !engine.runState->shopCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto& shop = *run.shopCtx;
    if (index >= shop.relics.size()) return false;
    auto& slot = shop.relics[index];
    if (slot.purchased || slot.relic == RelicId::NONE || !spendGold(engine, slot.price)) return false;
    slot.purchased = true;
    grantRelic(engine, createRelic(slot.relic));
    return true;
}

bool RunActions::buyShopPotion(GameEngine& engine, size_t index) {
    if (!engine.runState || engine.runState->phase != RunPhase::SHOP || !engine.runState->shopCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto& shop = *run.shopCtx;
    if (index >= shop.potions.size()) return false;
    auto& slot = shop.potions[index];
    if (slot.purchased || slot.potion == PotionId::NONE || run.gold < slot.price) return false;
    // 先校验药水槽位与获取拦截（如 Sozu），成功后再扣款标记售出
    if (!obtainPotion(engine, createPotion(slot.potion))) return false;
    spendGold(engine, slot.price);
    slot.purchased = true;
    return true;
}

bool RunActions::buyShopCardRemoval(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::SHOP || !engine.runState->shopCtx) {
        return false;
    }
    auto& run = *engine.runState;
    auto& shop = *run.shopCtx;
    if (!shop.cardRemovalAvailable || run.gold < shop.cardRemovalPrice ||
        !openDeckSelect(engine, DeckSelectPurpose::REMOVE, RunPhase::SHOP, 1, 1)) {
        return false;
    }
    spendGold(engine, shop.cardRemovalPrice);
    shop.cardRemovalAvailable = false;
    run.cardRemovalCost += kEconomyConfig.cardRemovalStep;
    return true;
}

bool RunActions::leaveShop(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::SHOP) {
        return false;
    }
    engine.runState->shopCtx.reset();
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
    healOutOfCombat(engine, healAmount);
    // 未来接入捕梦网/古茶具时，在此发布 ON_REST（只填 rewardCtx 或 counter，不改 phase）
    run.phase = run.rewardCtx.has_value() ? RunPhase::REWARD : RunPhase::MAP;
    return true;
}

bool RunActions::restUpgradeCard(GameEngine& engine, size_t deckIndex) {
    if (!engine.runState || engine.runState->phase != RunPhase::REST) {
        return false;
    }
    if (!upgradeCardInMasterDeck(engine, deckIndex)) {
        return false;
    }
    engine.runState->phase = RunPhase::MAP;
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
            const auto& card = run.masterDeck[i];
            if (!card) continue;
            if ((purpose == DeckSelectPurpose::REMOVE || purpose == DeckSelectPurpose::TRANSFORM) &&
                (card->def().base.flags & CARD_FLAG_SOULBOUND) != 0) {
                continue;
            }
            candidates.push_back(i);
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

    // 倒序处理以免删除元素时导致前序索引偏移；持有一份 shared_ptr 确保 REMOVE 后回调期间仍有效
    std::sort(deckIndices.rbegin(), deckIndices.rend());
    std::shared_ptr<AbstractCard> lastSelectedCard;
    for (size_t idx : deckIndices) {
        if (ctx.returnPhase == RunPhase::EVENT) {
            lastSelectedCard = run.masterDeck[idx];
        }
        switch (ctx.purpose) {
            case DeckSelectPurpose::UPGRADE:
                upgradeCardInMasterDeck(engine, idx);
                break;
            case DeckSelectPurpose::REMOVE:
                removeCardFromMasterDeck(engine, idx);
                break;
            case DeckSelectPurpose::TRANSFORM: {
                auto replacement = RewardSystem::pickTransformCard(run, *run.masterDeck[idx]);
                if (replacement) {
                    removeCardFromMasterDeck(engine, idx);
                    addCardToMasterDeck(engine, std::move(replacement));
                }
                break;
            }
        }
    }

    run.deckSelectCtx.reset();
    if (ctx.returnPhase == RunPhase::EVENT) {
        auto outcome = EventSystem::onDeckSelectReturned(engine, lastSelectedCard.get());
        run.phase = outcome.nextPhase;
    } else {
        run.phase = ctx.returnPhase;
    }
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
