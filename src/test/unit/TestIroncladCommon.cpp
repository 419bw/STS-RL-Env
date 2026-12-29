#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/action/PlayerActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/relic/Relics.h"
#include "src/test/TestHelpers.h"

namespace {

TestHelpers::CombatFixture createIroncladEngine(int monsterHp = 300) {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", monsterHp), 42);
    fx.engine.actionManager.addAction(std::make_unique<GainEnergyAction>(fx.engine.combatState->player, 2));
    fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
    return fx;
}

std::shared_ptr<AbstractCard> makeUpgraded(CardId id) {
    auto card = createCard(id);
    card->upgrade();
    return card;
}

class DummyPowerCard final : public CloneableCard<DummyPowerCard> {
public:
    DummyPowerCard() : CloneableCard("DummyPower", 1, CardType::POWER, CardTarget::SELF) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
};

}  // namespace

TEST_CASE("PlayTopCardAction preserves front-batch FIFO ordering and handles edge cases", "[havoc][action][unit]") {
    SECTION("Havoc+ playing ShrugItOff with empty discard does not reshuffle itself") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto havoc = makeUpgraded(CardId::HAVOC);
        engine.combatState->hand.push_back(havoc);
        engine.combatState->drawPile.push_back(createCard(CardId::SHRUG_IT_OFF));

        REQUIRE(PlayerActions::playCard(engine, flow, havoc, nullptr));
        REQUIRE(engine.combatState->hand.empty());
        REQUIRE(engine.combatState->discardPile.size() == 1);
        REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::HAVOC);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::SHRUG_IT_OFF);
        REQUIRE(engine.combatState->player->block == 8);
    }

    SECTION("Sequential PlayTopCardActions resolve card 1 completely before card 2") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto m = engine.combatState->monsters[0];
        // drawPile 栈顶是 back()：先打 Defend，再打 Strike
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        engine.combatState->drawPile.push_back(createCard(CardId::DEFEND));

        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(false));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(engine.combatState->discardPile.size() == 2);
        REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::DEFEND);
        REQUIRE(engine.combatState->discardPile[1]->cardId == CardId::STRIKE);
        REQUIRE(engine.combatState->player->block == 5);
        REQUIRE(m->current_hp == 294);
    }

    SECTION("Nested Havoc+ -> Havoc -> Strike resolves without deadlock") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto m = engine.combatState->monsters[0];
        auto havocPlus = makeUpgraded(CardId::HAVOC);
        engine.combatState->hand.push_back(havocPlus);
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        engine.combatState->drawPile.push_back(createCard(CardId::HAVOC));

        REQUIRE(PlayerActions::playCard(engine, flow, havocPlus, nullptr));
        REQUIRE(m->current_hp == 294);
        REQUIRE(engine.combatState->exhaustPile.size() == 2);
        REQUIRE(engine.combatState->limbo.empty());
    }

    SECTION("Havoc+ -> Headbutt pauses for selection and resumes cleanly") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto havocPlus = makeUpgraded(CardId::HAVOC);
        engine.combatState->hand.push_back(havocPlus);
        engine.combatState->discardPile.push_back(createCard(CardId::DEFEND));
        engine.combatState->drawPile.push_back(createCard(CardId::HEADBUTT));

        REQUIRE(PlayerActions::playCard(engine, flow, havocPlus, nullptr));
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);

        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(engine.combatState->drawPile.size() == 1);
        REQUIRE(engine.combatState->drawPile.back()->cardId == CardId::DEFEND);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::HEADBUTT);
        REQUIRE(engine.combatState->limbo.empty());
    }

    SECTION("Unplayable top card is still exhausted and cleared from limbo") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        int playingCount = 0;
        int playedCount = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) {
            ++playingCount;
            return true;
        });
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED, [&](GameEngine&, void*) {
            ++playedCount;
            return true;
        });

        auto havoc = createCard(CardId::HAVOC);
        engine.combatState->hand.push_back(havoc);
        engine.combatState->drawPile.push_back(createCard(CardId::WOUND));

        REQUIRE(PlayerActions::playCard(engine, flow, havoc, nullptr));
        REQUIRE(playingCount == 1);
        REQUIRE(playedCount == 1);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::WOUND);
        REQUIRE(engine.combatState->limbo.empty());
    }

    SECTION("Havoc playing Whirlwind reads remaining energy without spending it and overwrites stale energyOnUse") {
        const struct {
            bool withChemicalX;
            int expectedHits;
        } cases[] = {
            {false, 2},
            {true, 4},
        };

        for (const auto& tc : cases) {
            auto fx = createIroncladEngine();
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto p = engine.combatState->player;
            auto m = engine.combatState->monsters[0];
            p->resetEnergy(3);
            if (tc.withChemicalX) {
                p->addRelic(createRelic(RelicId::CHEMICAL_X), engine);
            }

            auto havoc = createCard(CardId::HAVOC);
            auto whirlwind = createCard(CardId::WHIRLWIND);
            whirlwind->energyOnUse = 9;
            engine.combatState->hand.push_back(havoc);
            engine.combatState->drawPile.push_back(whirlwind);

            REQUIRE(PlayerActions::playCard(engine, flow, havoc, nullptr));
            REQUIRE(p->getEnergy() == 2);
            REQUIRE(m->current_hp == 300 - tc.expectedHits * whirlwind->stats().damage);
            REQUIRE(engine.combatState->exhaustPile.size() == 1);
            REQUIRE(engine.combatState->exhaustPile[0] == whirlwind);
        }
    }

    SECTION("Havoc playing Strike emits ON_CARD_PLAYING and ON_CARD_PLAYED for both cards") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        int playingCount = 0;
        int playedCount = 0;
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) {
            ++playingCount;
            return true;
        });
        engine.eventBus.subscribe(EventType::ON_CARD_PLAYED, [&](GameEngine&, void*) {
            ++playedCount;
            return true;
        });

        auto havoc = createCard(CardId::HAVOC);
        engine.combatState->hand.push_back(havoc);
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));

        REQUIRE(PlayerActions::playCard(engine, flow, havoc, nullptr));
        REQUIRE(playingCount == 2);
        REQUIRE(playedCount == 2);
    }

    SECTION("PlayTopCardAction with forceExhaust does not exhaust or discard Power cards") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        engine.combatState->drawPile.push_back(std::make_shared<DummyPowerCard>());

        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(true));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(engine.combatState->exhaustPile.empty());
        REQUIRE(engine.combatState->discardPile.empty());
        REQUIRE(engine.combatState->limbo.empty());
    }
}

TEST_CASE("Ironclad Common card rules and scaling", "[card][ironclad][unit]") {
    SECTION("Clash requires every card in hand to be an Attack") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto clash = createCard(CardId::CLASH);
        auto strike = createCard(CardId::STRIKE);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {clash, strike, defend};

        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, clash, engine.combatState->monsters[0]));

        engine.combatState->hand.pop_back();
        REQUIRE(PlayerActions::playCard(engine, flow, clash, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->monsters[0]->current_hp == 286);
    }

    SECTION("HeavyBlade multiplies Strength by 3x base and 5x upgraded") {
        const struct { bool upgraded; int expectedDmg; } cases[] = {
            {false, 14 + 3 * 3},
            {true, 14 + 3 * 5},
        };
        for (const auto& tc : cases) {
            auto fx = createIroncladEngine();
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto p = engine.combatState->player;
            auto m = engine.combatState->monsters[0];
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                p, p, createPower(PowerId::STRENGTH, 3)));
            engine.actionManager.executeUntilBlocked(engine, flow);

            auto hb = tc.upgraded ? makeUpgraded(CardId::HEAVY_BLADE) : createCard(CardId::HEAVY_BLADE);
            engine.combatState->hand.push_back(hb);
            REQUIRE(PlayerActions::playCard(engine, flow, hb, m));
            REQUIRE(m->current_hp == 300 - tc.expectedDmg);
        }
    }

    SECTION("PerfectedStrike counts combat piles including self and excludes exhausted strikes") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto ps = createCard(CardId::PERFECTED_STRIKE);
        engine.combatState->hand = {ps, createCard(CardId::STRIKE)};
        engine.combatState->drawPile = {createCard(CardId::TWIN_STRIKE)};
        engine.combatState->discardPile = {createCard(CardId::POMMEL_STRIKE)};
        engine.combatState->exhaustPile = {createCard(CardId::STRIKE)};

        // 4 张含 Strike（自身 + 手牌 Strike + 抽牌 Twin Strike + 弃牌 Pommel Strike）
        REQUIRE(PlayerActions::playCard(engine, flow, ps, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->monsters[0]->current_hp == 300 - (6 + 2 * 4));
    }

    SECTION("BodySlam deals damage equal to current block") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        engine.combatState->player->block = 17;
        auto bs = createCard(CardId::BODY_SLAM);
        engine.combatState->hand.push_back(bs);

        REQUIRE(PlayerActions::playCard(engine, flow, bs, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->monsters[0]->current_hp == 283);
    }

    SECTION("Flex grants temporary Strength reverted by LoseStrength at turn end") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        auto flex = createCard(CardId::FLEX);
        engine.combatState->hand.push_back(flex);

        REQUIRE(PlayerActions::playCard(engine, flow, flex, nullptr));
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);

        engine.eventBus.publish(EventType::ON_TURN_END, engine, p.get());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(p->getPower(PowerId::STRENGTH) == nullptr);
        REQUIRE(p->getPower(PowerId::LOSE_STRENGTH) == nullptr);
    }

    SECTION("Armaments filters unupgradable cards and Armaments+ upgrades all eligible cards") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto arm = createCard(CardId::ARMAMENTS);
        auto upgradedStrike = makeUpgraded(CardId::STRIKE);
        auto wound = createCard(CardId::WOUND);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {arm, upgradedStrike, wound, defend};

        REQUIRE(PlayerActions::playCard(engine, flow, arm, nullptr));
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(engine.combatState->selectionCtx.has_value());
        REQUIRE(engine.combatState->selectionCtx->choices.size() == 1);
        REQUIRE(engine.combatState->selectionCtx->choices[0] == defend);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(defend->upgraded);
        REQUIRE_FALSE(wound->upgraded);

        auto armPlus = makeUpgraded(CardId::ARMAMENTS);
        auto strike2 = createCard(CardId::STRIKE);
        engine.combatState->hand.push_back(armPlus);
        engine.combatState->hand.push_back(strike2);
        REQUIRE(PlayerActions::playCard(engine, flow, armPlus, nullptr));
        REQUIRE(strike2->upgraded);
        REQUIRE_FALSE(wound->upgraded);
    }

    SECTION("Anger copies to discard, WildStrike shuffles Wound into draw, Warcry places card on top") {
        auto fx = createIroncladEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto anger = createCard(CardId::ANGER);
        auto wild = createCard(CardId::WILD_STRIKE);
        engine.combatState->hand = {anger, wild};

        REQUIRE(PlayerActions::playCard(engine, flow, anger, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->discardPile.size() == 2);
        REQUIRE(PlayerActions::playCard(engine, flow, wild, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->drawPile.size() == 1);
        REQUIRE(engine.combatState->drawPile[0]->cardId == CardId::WOUND);

        auto warcry = createCard(CardId::WARCRY);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {warcry, defend};
        REQUIRE(PlayerActions::playCard(engine, flow, warcry, nullptr));
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(engine.combatState->drawPile.size() == 1);
        REQUIRE(engine.combatState->drawPile.back()->cardId == CardId::DEFEND);
    }
}
