#include <catch_amalgamated.hpp>
#include <vector>
#include "src/action/CardPlayActions.h"
#include "src/action/CombatActions.h"
#include "src/action/LambdaAction.h"
#include "src/action/PowerActions.h"
#include "src/card/Cards.h"
#include "src/core/Queries.h"
#include "src/event/EventBus.h"
#include "src/power/Powers.h"
#include "src/test/TestHelpers.h"

TEST_CASE("ActionManager queue ordering, priority, and blocking contracts", "[actionmanager][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    std::vector<int> order;

    SECTION("FIFO ordering and addActionToFront priority") {
        engine.actionManager.addAction(LambdaAction::make(
            player, [&order](GameEngine&, Character*) { order.push_back(2); }));
        engine.actionManager.addActionToFront(LambdaAction::make(
            player, [&order](GameEngine&, Character*) { order.push_back(1); }));
        engine.actionManager.addAction(LambdaAction::make(
            player, [&order](GameEngine&, Character*) { order.push_back(3); }));

        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(order == std::vector<int>{1, 2, 3});
        REQUIRE(engine.actionManager.isQueueEmpty());
    }

    SECTION("Blocking action pauses remaining queue until selection completes") {
        engine.combatState->hand.push_back(createCard(CardId::STRIKE));
        engine.actionManager.addAction(LambdaAction::make(
            player, [&order](GameEngine&, Character*) { order.push_back(1); }));
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::DISCARD_FROM_HAND, 1, 1));
        engine.actionManager.addAction(LambdaAction::make(
            player, [&order](GameEngine&, Character*) { order.push_back(2); }));

        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(order == std::vector<int>{1});
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);

        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(order == std::vector<int>{1, 2});
        REQUIRE(engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
    }
}

TEST_CASE("LambdaAction skips execution when source expires or dies", "[lambdaaction][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    int runs = 0;

    SECTION("alive source executes") {
        engine.actionManager.addAction(LambdaAction::make(
            engine.combatState->player, [&runs](GameEngine&, Character*) { ++runs; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(runs == 1);
    }

    SECTION("expired weak_ptr skips") {
        engine.actionManager.addAction(LambdaAction::make(
            std::weak_ptr<Character>(), [&runs](GameEngine&, Character*) { ++runs; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(runs == 0);
    }

    SECTION("dead source skips") {
        auto dead = std::make_shared<Player>("Dead", 0);
        engine.actionManager.addAction(LambdaAction::make(
            dead, [&runs](GameEngine&, Character*) { ++runs; }));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(runs == 0);
    }
}

TEST_CASE("EventBus auto-removes false-returning listeners and clear drops all", "[eventbus][unit]") {
    EventBus bus;
    GameEngine engine;
    int selfRemovingCalls = 0;
    int persistentCalls = 0;

    bus.subscribe(EventType::PHASE_ROUND_START, [&selfRemovingCalls](GameEngine&, void*) {
        return ++selfRemovingCalls < 2;
    });
    bus.subscribe(EventType::PHASE_ROUND_START, [&persistentCalls](GameEngine&, void*) {
        ++persistentCalls;
        return true;
    });

    bus.publish(EventType::PHASE_ROUND_START, engine);
    bus.publish(EventType::PHASE_ROUND_START, engine);
    bus.publish(EventType::PHASE_ROUND_START, engine);
    REQUIRE(selfRemovingCalls == 2);
    REQUIRE(persistentCalls == 3);

    bus.clear();
    bus.publish(EventType::PHASE_ROUND_START, engine);
    REQUIRE(persistentCalls == 3);
}

TEST_CASE("RandomDamageAction hits valid targets and skips invalid states", "[randomdamage][unit]") {
    SECTION("single alive target takes full damage") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Lone", 100));
        auto monster = fx.engine.combatState->monsters[0];
        fx.engine.actionManager.addAction(std::make_unique<RandomDamageAction>(
            fx.engine.combatState->player, 10, DamageType::ATTACK));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(monster->current_hp == 90);
    }

    SECTION("empty list, all dead targets, and dead source are no-ops") {
        struct Case { bool clearMonsters; bool killTargets; bool killSource; };
        const Case cases[] = {
            {true, false, false},
            {false, true, false},
            {false, false, true},
        };
        for (const auto& tc : cases) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
            auto source = fx.engine.combatState->player;
            if (tc.clearMonsters) {
                fx.engine.combatState->monsters.clear();
            } else if (tc.killTargets) {
                fx.engine.actionManager.addAction(
                    std::make_unique<LoseHpAction>(fx.engine.combatState->monsters[0], 999));
                fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
            }
            if (tc.killSource) {
                fx.engine.actionManager.addAction(std::make_unique<LoseHpAction>(source, 999));
                fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
            }
            fx.engine.actionManager.addAction(std::make_unique<RandomDamageAction>(
                source, 10, DamageType::ATTACK));
            REQUIRE_NOTHROW(fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow));
            if (!tc.clearMonsters && !tc.killTargets) {
                REQUIRE(fx.engine.combatState->monsters[0]->current_hp == 100);
            }
        }
    }
}

namespace {
struct BlockAllCardsRelic final : AbstractRelic {
    BlockAllCardsRelic() : AbstractRelic("TestBlockAll") {}
    void onQuery(CanPlayCardQuery& q) override { q.canPlay = false; }
};
}  // namespace

TEST_CASE("PlayCardAction recheckLegality and CardAfterPlay routing", "[cardplay][unit]") {
    auto monster = std::make_shared<Monster>("Target", 100);
    auto fx = TestHelpers::makeReadyCombat(monster);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto& combat = *engine.combatState;
    auto player = combat.player;
    combat.drawPile.clear();
    combat.discardPile.clear();
    combat.exhaustPile.clear();
    combat.hand.clear();

    SECTION("PlayTopCardAction skips unplayable Clash without triggering play events") {
        combat.hand.push_back(createCard(CardId::DEFEND));
        auto clash = createCard(CardId::CLASH);
        combat.drawPile.push_back(clash);
        int playingEvents = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) {
            ++playingEvents;
            return true;
        });

        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(playingEvents == 0);
        REQUIRE(monster->current_hp == 100);
        REQUIRE(combat.limbo.empty());
        REQUIRE(combat.discardPile == std::vector<std::shared_ptr<AbstractCard>>{clash});
    }

    SECTION("PlayTopCardAction under Entangle sends Strike to discard or exhaust") {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::ENTANGLE, 1)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        int exhaustEvents = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) {
            ++exhaustEvents;
            return true;
        });

        auto strike = createCard(CardId::STRIKE);
        combat.drawPile.push_back(strike);
        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(true));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(monster->current_hp == 100);
        REQUIRE(exhaustEvents == 1);
        REQUIRE(combat.limbo.empty());
        REQUIRE(combat.exhaustPile == std::vector<std::shared_ptr<AbstractCard>>{strike});
    }

    SECTION("Blocked POWER card does not evaporate when CanPlayCardQuery denies play") {
        player->addRelic(std::make_shared<BlockAllCardsRelic>(), engine);
        auto inflame = createCard(CardId::INFLAME);
        combat.drawPile.push_back(inflame);

        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(player->getPower(PowerId::STRENGTH) == nullptr);
        REQUIRE(combat.limbo.empty());
        REQUIRE(combat.discardPile == std::vector<std::shared_ptr<AbstractCard>>{inflame});
    }

    SECTION("CardAfterPlay::PURGE removes card from limbo without discard, exhaust, or event") {
        auto strike = createCard(CardId::STRIKE);
        combat.limbo.push_back(strike);
        int exhaustEvents = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_EXHAUSTED, [&](GameEngine&, void*) {
            ++exhaustEvents;
            return true;
        });

        CardPlayOptions opts;
        opts.freeToPlay = true;
        opts.afterPlay = CardAfterPlay::PURGE;
        engine.actionManager.addAction(std::make_unique<PlayCardAction>(strike, monster, opts));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(monster->current_hp == 94);
        REQUIRE(exhaustEvents == 0);
        REQUIRE(combat.limbo.empty());
        REQUIRE(combat.discardPile.empty());
        REQUIRE(combat.exhaustPile.empty());
    }
}
