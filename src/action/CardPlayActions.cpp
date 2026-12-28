#include "CardPlayActions.h"
#include "src/card/AbstractCard.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/system/DeckSystem.h"
#include "src/utils/Logger.h"
#include <algorithm>
#include <random>
#include <vector>

PlayCardAction::PlayCardAction(std::shared_ptr<AbstractCard> c,
                               std::shared_ptr<Character> tgt,
                               CardPlayOptions opts)
    : card(std::move(c)), target(std::move(tgt)), options(opts) {}

bool PlayCardAction::update(GameEngine& engine) {
    if (!card) return true;

    auto& combat = *engine.combatState;
    int effectiveCost = options.freeToPlay ? card->getEffectiveCost() : options.resolvedCost;
    if (effectiveCost == -1) {
        // 必须在 spendEnergy(-1) 之前捕获当前能量，同时覆盖历史残留值
        card->energyOnUse = combat.player->getEnergy();
    }
    if (!options.freeToPlay) {
        combat.player->spendEnergy(effectiveCost);
    }

    // 整体插到队头并保持内部 FIFO 顺序，防止外层善后或后续排队动作抢先执行
    engine.actionManager.runAsFrontBatch([&]() {
        engine.eventBus.publish(EventType::ON_CARD_PLAYING, engine, card.get());
        card->use(engine, target);
        engine.eventBus.publish(EventType::ON_CARD_PLAYED, engine, card.get());
        engine.actionManager.addAction(
            std::make_unique<UseCardAction>(card, options.forceExhaust));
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

    std::shared_ptr<Character> target = nullptr;
    bool canResolve = true;
    switch (card->targetType) {
        case CardTarget::ENEMY: {
            std::vector<std::shared_ptr<Monster>> alive;
            for (auto& m : combat.monsters) {
                if (!m->isDead()) alive.push_back(m);
            }
            if (alive.empty()) {
                canResolve = false;
            } else {
                std::uniform_int_distribution<size_t> dist(0, alive.size() - 1);
                target = alive[dist(combat.combatRng.cardRandomRng)];
            }
            break;
        }
        case CardTarget::SELF:
            target = combat.player;
            break;
        default:
            target = nullptr;
            break;
    }

    if (canResolve && !card->isUnplayable) {
        CardPlayOptions opts;
        opts.freeToPlay = true;
        opts.forceExhaust = exhaust;
        engine.actionManager.addActionToFront(
            std::make_unique<PlayCardAction>(card, target, opts));
    } else {
        engine.actionManager.addActionToFront(
            std::make_unique<UseCardAction>(card, exhaust));
    }
    return true;
}

bool UseCardAction::update(GameEngine& engine) {
    if (!targetCard) {
        return true;
    }

    DeckSystem::eraseFromLimbo(engine, targetCard);

    // 能力牌优先消失，即使 forceExhaust == true 也不消耗
    if (targetCard->type == CardType::POWER) {
        STS_LOG(*engine.combatState, "-> " << targetCard->id << " (能力牌) 已生效。\n");
    } else if (targetCard->isExhaust || forceExhaust) {
        engine.combatState->exhaustPile.push_back(targetCard);
        engine.eventBus.publish(EventType::ON_CARD_EXHAUSTED, engine, targetCard.get());
        STS_LOG(*engine.combatState, "-> " << targetCard->id << " 已消耗。\n");
    } else {
        engine.combatState->discardPile.push_back(targetCard);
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
    // 若出现第二种选牌过滤需求，改为传入可选 CardFilter 回调而非继续叠加 purpose 分支
    if (purpose == SelectionPurpose::UPGRADE_IN_HAND) {
        for (const auto& c : *pile) {
            if (!c->upgraded && c->type != CardType::STATUS && c->type != CardType::CURSE) {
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
