#include <catch_amalgamated.hpp>
#include <algorithm>
#include <vector>
#include "src/action/CardPlayActions.h"
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/test/TestHelpers.h"

namespace {

std::vector<std::shared_ptr<AbstractCard>>& pileRef(CombatState& state, PileType type) {
    switch (type) {
        case PileType::HAND: return state.hand;
        case PileType::DRAW_PILE: return state.drawPile;
        case PileType::DISCARD_PILE: return state.discardPile;
        case PileType::EXHAUST_PILE: return state.exhaustPile;
        case PileType::LIMBO: return state.limbo;
    }
    FAIL("Unexpected PileType");
    return state.hand;
}

}  // namespace

TEST_CASE("Card selection context guards, clamps, and rejects invalid choices", "[cardselection][unit]") {
    SECTION("Empty source pile skips selection and stays in PLAYING_CARD") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 1, 1));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(fx.engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE_FALSE(fx.engine.combatState->selectionCtx.has_value());
    }

    SECTION("maxSelection clamps to pile size and preserves minSelection and purpose") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        fx.engine.combatState->hand = {createCard(CardId::STRIKE), createCard(CardId::DEFEND)};

        fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::MOVE_TO_HAND, 0, 5));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(fx.engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(fx.engine.combatState->selectionCtx.has_value());
        REQUIRE(fx.engine.combatState->selectionCtx->purpose == SelectionPurpose::MOVE_TO_HAND);
        REQUIRE(fx.engine.combatState->selectionCtx->minSelection == 0);
        REQUIRE(fx.engine.combatState->selectionCtx->maxSelection == 2);
    }

    SECTION("Invalid counts, duplicates, out-of-range indices, and wrong phase are ignored") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        PlayerActions::chooseCard(fx.engine, fx.flow, 0);
        REQUIRE(fx.engine.combatState->currentPhase == StatePhase::PLAYING_CARD);

        fx.engine.combatState->hand = {createCard(CardId::STRIKE), createCard(CardId::DEADLY_POISON)};
        fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 1, 1));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        for (const std::vector<int>& bad : std::vector<std::vector<int>>{{}, {0, 1}, {-1}, {9}}) {
            PlayerActions::chooseCards(fx.engine, fx.flow, bad);
            REQUIRE(fx.engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
            REQUIRE(fx.engine.combatState->selectionCtx.has_value());
        }
        REQUIRE(fx.engine.combatState->exhaustPile.empty());

        auto dupFx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        dupFx.engine.combatState->hand = {
            createCard(CardId::STRIKE),
            createCard(CardId::DEADLY_POISON),
            createCard(CardId::WHIRLWIND),
        };
        dupFx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 2, 2));
        dupFx.engine.actionManager.executeUntilBlocked(dupFx.engine, dupFx.flow);
        PlayerActions::chooseCards(dupFx.engine, dupFx.flow, {0, 0});
        REQUIRE(dupFx.engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(dupFx.engine.combatState->exhaustPile.empty());
    }
}

TEST_CASE("Card selection routes exact cards across piles and snapshots real-time hand", "[cardselection][unit]") {
    SECTION("Single-card routing preserves exact card identity") {
        struct Case {
            PileType src;
            PileType dst;
            SelectionPurpose purpose;
            int pickIndex;
        };
        const Case cases[] = {
            {PileType::HAND, PileType::EXHAUST_PILE, SelectionPurpose::EXHAUST_FROM_HAND, 1},
            {PileType::HAND, PileType::DISCARD_PILE, SelectionPurpose::DISCARD_FROM_HAND, 0},
            {PileType::DISCARD_PILE, PileType::HAND, SelectionPurpose::MOVE_TO_HAND, 1},
            {PileType::DRAW_PILE, PileType::HAND, SelectionPurpose::MOVE_TO_HAND, 0},
            {PileType::EXHAUST_PILE, PileType::HAND, SelectionPurpose::MOVE_TO_HAND, 1},
        };

        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
            auto c0 = createCard(CardId::STRIKE);
            auto c1 = createCard(CardId::DEADLY_POISON);
            auto c2 = createCard(CardId::WHIRLWIND);
            auto& src = pileRef(*fx.engine.combatState, tc.src);
            src = {c0, c1, c2};
            auto expected = src[static_cast<size_t>(tc.pickIndex)];

            fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
                tc.src, tc.purpose, 1, 1));
            fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
            PlayerActions::chooseCard(fx.engine, fx.flow, tc.pickIndex);

            REQUIRE(fx.engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
            REQUIRE_FALSE(fx.engine.combatState->selectionCtx.has_value());
            auto& dst = pileRef(*fx.engine.combatState, tc.dst);
            REQUIRE(dst.size() == 1);
            REQUIRE(dst.back() == expected);
            REQUIRE(src.size() == 2);
            REQUIRE(std::find(src.begin(), src.end(), expected) == src.end());
        }
    }

    SECTION("Multi-card selection moves exact chosen identities and keeps unselected cards") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        auto strike = createCard(CardId::STRIKE);
        auto poison = createCard(CardId::DEADLY_POISON);
        auto whirlwind = createCard(CardId::WHIRLWIND);
        fx.engine.combatState->hand = {strike, poison, whirlwind};

        fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 2, 2));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        PlayerActions::chooseCards(fx.engine, fx.flow, {0, 2});

        REQUIRE(fx.engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(fx.engine.combatState->exhaustPile == std::vector<std::shared_ptr<AbstractCard>>{strike, whirlwind});
        REQUIRE(fx.engine.combatState->hand == std::vector<std::shared_ptr<AbstractCard>>{poison});
    }

    SECTION("Selection snapshots real-time pile state after queued DrawCardsAction") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50));
        auto original = createCard(CardId::STRIKE);
        auto drawn1 = createCard(CardId::DEADLY_POISON);
        auto drawn2 = createCard(CardId::WHIRLWIND);
        fx.engine.combatState->hand = {original};
        fx.engine.combatState->drawPile = {drawn1, drawn2};

        fx.engine.actionManager.addAction(std::make_unique<DrawCardsAction>(2));
        fx.engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::DISCARD_FROM_HAND, 1, 1));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);

        REQUIRE(fx.engine.combatState->selectionCtx.has_value());
        REQUIRE(fx.engine.combatState->selectionCtx->choices.size() == 3);

        // drawPile 栈顶为 back()：先抽 drawn2，再抽 drawn1
        PlayerActions::chooseCard(fx.engine, fx.flow, 2);
        REQUIRE(fx.engine.combatState->discardPile == std::vector<std::shared_ptr<AbstractCard>>{drawn1});
        REQUIRE(fx.engine.combatState->hand == std::vector<std::shared_ptr<AbstractCard>>{original, drawn2});
    }
}
