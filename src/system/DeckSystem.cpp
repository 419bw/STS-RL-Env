#include "src/system/DeckSystem.h"
#include "src/engine/GameEngine.h"
#include "src/core/Queries.h"
#include <algorithm>
#include <cassert>
#include <random>

// ==========================================
// shuffleDiscardIntoDraw - 洗牌并入抽牌堆
//
// 将弃牌堆全部移入抽牌堆，然后洗牌
// 发布 ON_SHUFFLE 事件
// ==========================================
void DeckSystem::shuffleDiscardIntoDraw(GameEngine& engine) {
    auto& combat = *engine.combatState;
    if (combat.discardPile.empty()) {
        return;
    }

    combat.drawPile.insert(
        combat.drawPile.end(),
        std::make_move_iterator(combat.discardPile.begin()),
        std::make_move_iterator(combat.discardPile.end())
    );
    combat.discardPile.clear();

    std::shuffle(
        combat.drawPile.begin(),
        combat.drawPile.end(),
        combat.combatRng.shuffleRng
    );

    engine.eventBus.publish(EventType::ON_SHUFFLE, engine);
    STS_LOG(combat, "[DeckSystem] 弃牌堆已洗入抽牌堆\n");
}

// ==========================================
// drawCards - 抽牌
//
// 抽牌流程：
// 1. 检查手牌是否已满（>= 10）
// 2. 若抽牌堆空且弃牌堆非空，自动洗牌
// 3. 抽指定数量
// 4. 每抽一张发布 ON_CARD_DRAWN
//
// 异常处理：
// - 手牌已满：停止抽牌
// - 两堆都空：停止抽牌
// - 洗牌后仍空：停止抽牌
// ==========================================
void DeckSystem::drawCards(GameEngine& engine, int amount) {
    auto& combat = *engine.combatState;
    CanDrawQuery query{combat.player.get(), true};
    combat.player->processQuery(query);
    if (!query.canDraw) {
        return;
    }
    for (int i = 0; i < amount; ++i) {
        if (combat.hand.size() >= 10) {
            STS_LOG(combat, "[DeckSystem] 手牌已满，停止抽牌\n");
            break;
        }

        if (combat.drawPile.empty() && combat.discardPile.empty()) {
            STS_LOG(combat, "[DeckSystem] 抽牌堆和弃牌堆均空，停止抽牌\n");
            break;
        }

        if (combat.drawPile.empty() && !combat.discardPile.empty()) {
            shuffleDiscardIntoDraw(engine);
            if (combat.drawPile.empty()) {
                STS_LOG(combat, "[DeckSystem] 洗牌后牌堆仍为空，停止抽牌\n");
                break;
            }
        }

        auto card = combat.drawPile.back();
        combat.drawPile.pop_back();

        combat.hand.push_back(card);
        engine.eventBus.publish(EventType::ON_CARD_DRAWN, engine, card.get());
    }
}

// ==========================================
// moveToDiscard - 移入弃牌堆
//
// 1. 从所有牌堆中移除该卡牌
// 2. 移入弃牌堆
// 3. 发布 ON_CARD_DISCARDED 事件
// ==========================================
void DeckSystem::moveToDiscard(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);

    combat.discardPile.push_back(card);
    engine.eventBus.publish(EventType::ON_CARD_DISCARDED, engine, card.get());
    STS_LOG(combat, "[DeckSystem] " << card->id << " 进入弃牌堆\n");
}

void DeckSystem::moveToDiscardSilent(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);
    combat.discardPile.push_back(card);
}

// ==========================================
// moveToExhaust - 移入消耗堆
//
// 1. 从所有牌堆中移除该卡牌
// 2. 移入消耗堆
// 3. 发布 ON_CARD_EXHAUSTED 事件
// ==========================================
void DeckSystem::moveToExhaust(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);

    combat.exhaustPile.push_back(card);
    engine.eventBus.publish(EventType::ON_CARD_EXHAUSTED, engine, card.get());
    card->onExhaust(engine, card);
    STS_LOG(combat, "[DeckSystem] " << card->id << " 进入消耗堆\n");
}

// ==========================================
// moveToHand - 移入手牌
//
// 爆牌判定：手牌 >= 10 时进入弃牌堆
// 直接移牌不属于抽牌/弃牌，两个分支均不发布 ON_CARD_DRAWN / ON_CARD_DISCARDED
// ==========================================
void DeckSystem::moveToHand(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);

    if (combat.hand.size() >= 10) {
        combat.discardPile.push_back(card);
        STS_LOG(combat, "[DeckSystem] 爆牌！ " << card->id << " 进入弃牌堆\n");
    } else {
        combat.hand.push_back(card);
        STS_LOG(combat, "[DeckSystem] " << card->id << " 进入手牌\n");
    }
}

void DeckSystem::moveToTopOfDraw(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);
    combat.drawPile.push_back(card);
}

void DeckSystem::moveToBottomOfDraw(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    eraseFromAllPiles(engine, card);
    combat.drawPile.insert(combat.drawPile.begin(), card);
}

void DeckSystem::moveInnateToTop(GameEngine& engine) {
    auto& draw = engine.combatState->drawPile;
    // 未来接入瓶装遗物（BottledFlame / Lightning / Tornado）时，在此一并判定置顶并计入 countInnateInDraw
    std::stable_partition(draw.begin(), draw.end(),
        [](const std::shared_ptr<AbstractCard>& c) { return !c->isInnate; });
}

int DeckSystem::countInnateInDraw(const GameEngine& engine) {
    const auto& draw = engine.combatState->drawPile;
    return static_cast<int>(std::count_if(draw.begin(), draw.end(),
        [](const std::shared_ptr<AbstractCard>& c) { return c->isInnate; }));
}

void DeckSystem::addCardToPile(GameEngine& engine, std::shared_ptr<AbstractCard> card, PileType pile) {
    auto& combat = *engine.combatState;
    switch (pile) {
        case PileType::HAND:
            if (combat.hand.size() >= 10) {
                combat.discardPile.push_back(card);
            } else {
                combat.hand.push_back(card);
            }
            break;
        case PileType::DRAW_PILE: {
            std::uniform_int_distribution<size_t> dist(0, combat.drawPile.size());
            size_t pos = dist(combat.combatRng.shuffleRng);
            combat.drawPile.insert(combat.drawPile.begin() + static_cast<ptrdiff_t>(pos), card);
            break;
        }
        case PileType::DISCARD_PILE:
            combat.discardPile.push_back(card);
            break;
        default:
            assert(false && "addCardToPile only supports HAND, DRAW_PILE, DISCARD_PILE");
            break;
    }
}

// ==========================================
// eraseFromLimbo - 从滞留区移除
//
// 只从 limbo 移除，不发布任何事件
// ==========================================
void DeckSystem::eraseFromLimbo(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;
    auto it = std::find(combat.limbo.begin(), combat.limbo.end(), card);
    if (it != combat.limbo.end()) {
        combat.limbo.erase(it);
    }
}

// ==========================================
// discardHand - 弃置所有手牌
//
// 将 hand 全部移入 discardPile
// ==========================================
void DeckSystem::discardHand(GameEngine& engine) {
    auto& combat = *engine.combatState;
    while (!combat.hand.empty()) {
        auto card = combat.hand.back();
        combat.hand.pop_back();
        combat.discardPile.push_back(card);
        engine.eventBus.publish(EventType::ON_CARD_DISCARDED, engine, card.get());
    }
    STS_LOG(combat, "[DeckSystem] 弃置所有手牌\n");
}

void DeckSystem::resetTurnCosts(GameEngine& engine) {
    auto& combat = *engine.combatState;
    auto clearPile = [](std::vector<std::shared_ptr<AbstractCard>>& pile) {
        for (auto& card : pile) {
            card->costForTurn = -99;
        }
    };
    clearPile(combat.drawPile);
    clearPile(combat.hand);
    clearPile(combat.discardPile);
    clearPile(combat.exhaustPile);
}

// ==========================================
// eraseFromAllPiles - 从所有牌堆中移除
//
// 从 drawPile / hand / discardPile / exhaustPile / limbo 中移除
// 私有方法，被 moveToDiscard/moveToExhaust/moveToHand 调用
// ==========================================
void DeckSystem::eraseFromAllPiles(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    auto& combat = *engine.combatState;

    auto eraseFrom = [&](std::vector<std::shared_ptr<AbstractCard>>& pile) {
        auto it = std::find(pile.begin(), pile.end(), card);
        if (it != pile.end()) {
            pile.erase(it);
        }
    };

    eraseFrom(combat.drawPile);
    eraseFrom(combat.hand);
    eraseFrom(combat.discardPile);
    eraseFrom(combat.exhaustPile);
    eraseFrom(combat.limbo);
}
