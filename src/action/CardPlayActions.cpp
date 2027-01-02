#include "CardPlayActions.h"
#include "src/card/AbstractCard.h"
#include "src/character/Character.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/system/DeckSystem.h"
#include "src/utils/Logger.h"
#include <algorithm>
#include <random>
#include <vector>

namespace {

// 未真正打出时的收尾：跳过 UseCardAction 的能力牌消失分支，避免被 Normality / Velvet Choker 等拦截的能力牌凭空蒸发
void finishUnplayedCard(GameEngine& engine,
                        const std::shared_ptr<AbstractCard>& card,
                        CardAfterPlay afterPlay) {
    DeckSystem::eraseFromLimbo(engine, card);
    if (afterPlay == CardAfterPlay::PURGE) {
        STS_LOG(*engine.combatState, "-> " << card->id << " 未打出，已销毁。\n");
    } else if (card->isExhaust || afterPlay == CardAfterPlay::EXHAUST) {
        engine.combatState->exhaustPile.push_back(card);
        engine.eventBus.publish(EventType::ON_CARD_EXHAUSTED, engine, card.get());
        card->onExhaust(engine, card);
        STS_LOG(*engine.combatState, "-> " << card->id << " 未打出，已消耗。\n");
    } else {
        engine.combatState->discardPile.push_back(card);
        STS_LOG(*engine.combatState, "-> " << card->id << " 未打出，已进弃牌堆。\n");
    }
}

}  // namespace

bool canPlayCard(GameEngine& engine,
                 const std::shared_ptr<AbstractCard>& card,
                 const std::shared_ptr<Character>& target) {
    if (!card->canUse(engine, target)) {
        return false;
    }
    CanPlayCardQuery query{engine.combatState->player.get(), card.get(), target.get(), true};
    engine.combatState->player->processQuery(query);
    if (!query.canPlay) {
        return false;
    }
    for (const auto& hc : engine.combatState->hand) {
        if (hc && hc.get() != card.get() && !hc->canPlayOtherCardInHand(engine, *card)) {
            return false;
        }
    }
    return true;
}

PlayCardAction::PlayCardAction(std::shared_ptr<AbstractCard> c,
                               std::shared_ptr<Character> tgt,
                               CardPlayOptions opts)
    : card(std::move(c)), target(std::move(tgt)), options(opts) {}

bool PlayCardAction::update(GameEngine& engine) {
    if (!card) return true;

    if (options.recheckLegality && !canPlayCard(engine, card, target)) {
        finishUnplayedCard(engine, card, options.afterPlay);
        return true;
    }

    auto& combat = *engine.combatState;
    int effectiveCost = options.freeToPlay ? card->getEffectiveCost() : options.resolvedCost;
    if (effectiveCost == -1 && !options.preserveEnergyOnUse) {
        // 必须在 spendEnergy(-1) 之前捕获当前能量，同时覆盖历史残留值
        card->energyOnUse = combat.player->getEnergy();
    }
    if (!options.freeToPlay) {
        combat.player->spendEnergy(effectiveCost);
    }
    card->freeToPlayOnce = false;

    int rawEnergyOnUse = card->energyOnUse;

    // 整体插到队头并保持内部 FIFO 顺序，防止外层善后或后续排队动作抢先执行
    engine.actionManager.runAsFrontBatch([&]() {
        combat.cardsPlayedThisTurn++;
        engine.eventBus.publish(EventType::ON_CARD_PLAYING, engine, card.get());
        card->use(engine, target);
        CardPlayedContext playedCtx{card.get(), target, options.afterPlay, rawEnergyOnUse, 0};
        engine.eventBus.publish(EventType::ON_CARD_PLAYED, engine, &playedCtx);
        // 回调约定只入队动作、不同步改 hand，直接遍历避免每次打牌拷贝 vector
        for (const auto& hc : combat.hand) {
            if (hc && hc.get() != card.get()) {
                hc->onOtherCardPlayedInHand(engine, hc);
            }
        }
        engine.actionManager.addAction(
            std::make_unique<UseCardAction>(card, options.afterPlay));
        for (int i = 0; i < playedCtx.replayCount; ++i) {
            auto copy = card->clone();
            copy->energyOnUse = rawEnergyOnUse;
            combat.limbo.push_back(copy);

            CardPlayOptions replayOpts;
            replayOpts.freeToPlay = true;
            replayOpts.recheckLegality = true;
            replayOpts.preserveEnergyOnUse = true;
            replayOpts.afterPlay = CardAfterPlay::PURGE;
            engine.actionManager.addAction(
                std::make_unique<PlayCardAction>(copy, target, replayOpts));
        }
    });
    return true;
}

bool PlayTopCardAction::update(GameEngine& engine) {
    auto& combat = *engine.combatState;
    if (combat.drawPile.empty()) {
        if (combat.discardPile.empty()) {
            return true;
        }
        DeckSystem::shuffleDiscardIntoDraw(engine);
    }

    auto card = combat.drawPile.back();
    combat.drawPile.pop_back();
    combat.limbo.push_back(card);

    CardAfterPlay afterPlay = exhaust ? CardAfterPlay::EXHAUST : CardAfterPlay::NORMAL;
    std::shared_ptr<Character> target = nullptr;
    switch (card->targetType) {
        case CardTarget::ENEMY: {
            std::vector<std::shared_ptr<Monster>> alive;
            for (auto& m : combat.monsters) {
                if (!m->isDead()) alive.push_back(m);
            }
            if (alive.empty()) {
                finishUnplayedCard(engine, card, afterPlay);
                return true;
            }
            std::uniform_int_distribution<size_t> dist(0, alive.size() - 1);
            target = alive[dist(combat.combatRng.cardRandomRng)];
            break;
        }
        case CardTarget::SELF:
            target = combat.player;
            break;
        default:
            target = nullptr;
            break;
    }

    // 刻意沿用单队列 addActionToFront 而非原版的 actions + cardQueue 双队列：
    // 保证 limbo 中只停留当前结算牌，避免多牌滞留引发升级/洗牌遗漏及能力牌蒸发等原版 Bug，
    // 也让 Havoc 等连环翻牌符合直觉顺序（目标在上一张结算完后现选，无需 randomTarget 延迟标记）。
    CardPlayOptions opts;
    opts.freeToPlay = true;
    opts.recheckLegality = true;
    opts.afterPlay = afterPlay;
    engine.actionManager.addActionToFront(
        std::make_unique<PlayCardAction>(card, target, opts));
    return true;
}

bool UseCardAction::update(GameEngine& engine) {
    if (!targetCard) {
        return true;
    }

    DeckSystem::eraseFromLimbo(engine, targetCard);

    if (afterPlay == CardAfterPlay::PURGE) {
        STS_LOG(*engine.combatState, "-> " << targetCard->id << " 已销毁。\n");
    } else if (targetCard->type == CardType::POWER) {
        // 能力牌生效后优先消失，即使 afterPlay == EXHAUST 也不消耗
        STS_LOG(*engine.combatState, "-> " << targetCard->id << " (能力牌) 已生效。\n");
    } else {
        CardExhaustQuery exhaustQuery{
            engine.combatState->player.get(),
            targetCard.get(),
            targetCard->isExhaust || afterPlay == CardAfterPlay::EXHAUST};
        engine.combatState->player->processQuery(exhaustQuery);
        if (exhaustQuery.exhaust) {
            engine.combatState->exhaustPile.push_back(targetCard);
            engine.eventBus.publish(EventType::ON_CARD_EXHAUSTED, engine, targetCard.get());
            targetCard->onExhaust(engine, targetCard);
            STS_LOG(*engine.combatState, "-> " << targetCard->id << " 已消耗。\n");
        } else {
            engine.combatState->discardPile.push_back(targetCard);
        }
    }

    return true;
}

bool RequestCardSelectionAction::update(GameEngine& engine) {
    std::vector<std::shared_ptr<AbstractCard>>* pile = nullptr;

    switch (sourcePileType) {
        case PileType::HAND:
            pile = &engine.combatState->hand;
            break;
        case PileType::DRAW_PILE:
            pile = &engine.combatState->drawPile;
            break;
        case PileType::DISCARD_PILE:
            pile = &engine.combatState->discardPile;
            break;
        case PileType::EXHAUST_PILE:
            pile = &engine.combatState->exhaustPile;
            break;
        case PileType::LIMBO:
            pile = &engine.combatState->limbo;
            break;
        default:
            pile = nullptr;
            STS_LOG(*engine.combatState, "[警告] 未知的牌堆类型: " << static_cast<int>(sourcePileType));
            break;
    }

    if (!pile || pile->empty()) {
        return true;
    }

    std::vector<std::shared_ptr<AbstractCard>> candidates;
    if (filter) {
        for (const auto& c : *pile) {
            if (filter(c)) {
                candidates.push_back(c);
            }
        }
        if (candidates.empty()) {
            return true;
        }
    } else {
        candidates = *pile;
    }

    engine.combatState->currentPhase = StatePhase::WAITING_FOR_CARD_SELECTION;

    CardSelectionContext ctx;
    ctx.choices = candidates;
    ctx.purpose = purpose;
    ctx.minSelection = std::min(this->minSelection, static_cast<int>(candidates.size()));
    ctx.maxSelection = std::min(this->maxSelection, static_cast<int>(candidates.size()));
    ctx.param = param;
    engine.combatState->selectionCtx = ctx;

    if (ctx.minSelection == ctx.maxSelection) {
        STS_LOG(*engine.combatState, "[选牌请求] 请选择 " << ctx.minSelection << " 张牌\n");
    } else {
        STS_LOG(*engine.combatState, "[选牌请求] 请选择 " << ctx.minSelection << "-" << ctx.maxSelection << " 张牌\n");
    }
    for (size_t i = 0; i < candidates.size(); ++i) {
        STS_LOG(*engine.combatState, "  [" << i << "] " << candidates[i]->id << "\n");
    }

    return true;
}
