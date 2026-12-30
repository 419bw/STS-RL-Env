#include "DeckActions.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/system/DeckSystem.h"
#include <algorithm>

bool UpgradeCardAction::update(GameEngine&) {
    if (targetCard && targetCard->canUpgrade()) {
        targetCard->upgrade();
    }
    return true;
}

bool MoveCardToTopOfDrawAction::update(GameEngine& engine) {
    DeckSystem::moveToTopOfDraw(engine, targetCard);
    return true;
}

bool MakeTempCardAction::update(GameEngine& engine) {
    for (int i = 0; i < count; ++i) {
        auto copy = (i == 0) ? card : card->clone();
        DeckSystem::addCardToPile(engine, copy, targetPile);
    }
    return true;
}

bool SpecificCardExhaustAction::update(GameEngine& engine) {
    if (targetCard) {
        DeckSystem::moveToExhaust(engine, targetCard);
    }
    return true;
}

bool MoveCardToHandAction::update(GameEngine& engine) {
    if (targetCard) {
        DeckSystem::moveToHand(engine, targetCard);
    }
    return true;
}

bool SpecificCardDiscardAction::update(GameEngine& engine) {
    if (targetCard) {
        DeckSystem::moveToDiscard(engine, targetCard);
    }
    return true;
}

bool DrawCardsAction::update(GameEngine& engine) {
    DeckSystem::drawCards(engine, amount);
    return true;
}

bool ShuffleDiscardIntoDrawAction::update(GameEngine& engine) {
    DeckSystem::shuffleDiscardIntoDraw(engine);
    return true;
}

bool PrepareOpeningDeckAction::update(GameEngine& engine) {
    DeckSystem::shuffleDiscardIntoDraw(engine);
    DeckSystem::moveInnateToTop(engine);
    return true;
}

bool DrawTurnStartAction::update(GameEngine& engine) {
    int drawCount = baseAmount;
    if (engine.combatState->turnCount == 1) {
        drawCount = std::max(drawCount, std::min(10, DeckSystem::countInnateInDraw(engine)));
    }
    DeckSystem::drawCards(engine, drawCount);
    return true;
}

bool EndOfTurnHandAction::update(GameEngine& engine) {
    const auto& hand = engine.combatState->hand;

    // 整体插到队头，保证先于 DiscardHandAction 完成自触发与虚无消耗
    engine.actionManager.runAsFrontBatch([&]() {
        // 先跑 onEndOfTurnInHand（如 Burn / Regret），此时手牌仍含未消耗的虚无牌；回调约定只入队不改 hand
        for (const auto& card : hand) {
            card->onEndOfTurnInHand(engine, card);
        }
        for (const auto& card : hand) {
            if (card->isEthereal) {
                engine.actionManager.addAction(
                    std::make_unique<SpecificCardExhaustAction>(card));
            }
        }
    });
    return true;
}

bool DiscardHandAction::update(GameEngine& engine) {
    DeckSystem::discardHand(engine);
    return true;
}

bool ResetTurnCostsAction::update(GameEngine& engine) {
    DeckSystem::resetTurnCosts(engine);
    return true;
}
