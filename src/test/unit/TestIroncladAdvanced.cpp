#include <catch_amalgamated.hpp>
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/action/PlayerActions.h"
#include "src/action/PowerActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/relic/Relics.h"
#include "src/test/TestHelpers.h"

namespace {

std::shared_ptr<AbstractCard> makeUpgradedCard(CardId id) {
    auto card = createCard(id);
    card->upgrade();
    return card;
}

}  // namespace

TEST_CASE("Offering trades HP for energy, draw, exhaust, and respects TungstenRod", "[card][ironclad][offering][unit]") {
    struct Case { bool upgraded; bool withRod; int expectedHpLoss; int expectedDraw; };
    const Case cases[] = {
        {false, false, 6, 3},
        {true, true, 5, 5},
    };
    for (const auto& tc : cases) {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        if (tc.withRod) {
            p->addRelic(createRelic(RelicId::TUNGSTEN_ROD), engine);
        }
        int initHp = p->current_hp;
        int initEnergy = p->getEnergy();
        for (int i = 0; i < 6; ++i) {
            engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        }
        auto offering = tc.upgraded ? makeUpgradedCard(CardId::OFFERING) : createCard(CardId::OFFERING);
        engine.combatState->hand = {offering};

        REQUIRE(PlayerActions::playCard(engine, flow, offering, nullptr));
        REQUIRE(p->current_hp == initHp - tc.expectedHpLoss);
        REQUIRE(p->getEnergy() == initEnergy + 2);
        REQUIRE(static_cast<int>(engine.combatState->hand.size()) == tc.expectedDraw);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0]->cardId == CardId::OFFERING);
    }
}

TEST_CASE("TrueGrit exhausts randomly unupgraded and pauses for choice when upgraded", "[card][ironclad][true_grit][unit]") {
    SECTION("Unupgraded exhausts one other hand card and handles solo hand safely") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto grit = createCard(CardId::TRUE_GRIT);
        auto strike = createCard(CardId::STRIKE);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {grit, strike, defend};

        REQUIRE(PlayerActions::playCard(engine, flow, grit, nullptr));
        REQUIRE(engine.combatState->player->block == grit->stats().block);
        REQUIRE(engine.combatState->hand.size() == 1);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0] != grit);

        auto soloGrit = createCard(CardId::TRUE_GRIT);
        engine.combatState->hand = {soloGrit};
        REQUIRE(PlayerActions::playCard(engine, flow, soloGrit, nullptr));
        REQUIRE(engine.combatState->hand.empty());
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
    }

    SECTION("Upgraded requests hand selection and exhausts chosen card") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto gritPlus = makeUpgradedCard(CardId::TRUE_GRIT);
        auto strike = createCard(CardId::STRIKE);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {gritPlus, strike, defend};

        REQUIRE(PlayerActions::playCard(engine, flow, gritPlus, nullptr));
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        PlayerActions::chooseCard(engine, flow, 1);

        REQUIRE(engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(engine.combatState->exhaustPile.size() == 1);
        REQUIRE(engine.combatState->exhaustPile[0] == defend);
        REQUIRE(engine.combatState->hand.size() == 1);
        REQUIRE(engine.combatState->hand[0] == strike);
    }
}

TEST_CASE("Uppercut applies Weak before Vulnerable and interacts with Artifact", "[card][ironclad][uppercut][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto target = engine.combatState->monsters[0];
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        target, target, createPower(PowerId::ARTIFACT, 1)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    auto uppercut = makeUpgradedCard(CardId::UPPERCUT);
    engine.combatState->hand = {uppercut};
    REQUIRE(PlayerActions::playCard(engine, flow, uppercut, target));

    REQUIRE(target->getPower(PowerId::ARTIFACT) == nullptr);
    REQUIRE(target->getPower(PowerId::WEAK) == nullptr);
    REQUIRE(target->getPower(PowerId::VULNERABLE) != nullptr);
    REQUIRE(target->getPower(PowerId::VULNERABLE)->getAmount() == 2);
}

TEST_CASE("DemonForm leaves deck piles and grants Strength each player turn start", "[card][ironclad][demon_form][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto p = engine.combatState->player;
    auto df = createCard(CardId::DEMON_FORM);
    engine.combatState->hand = {df};

    REQUIRE(PlayerActions::playCard(engine, flow, df, nullptr));
    REQUIRE(engine.combatState->discardPile.empty());
    REQUIRE(engine.combatState->exhaustPile.empty());
    REQUIRE(p->getPower(PowerId::DEMON_FORM)->getAmount() == 2);
    REQUIRE(p->getPower(PowerId::STRENGTH) == nullptr);

    PlayerActions::endTurn(engine, flow);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);

    PlayerActions::endTurn(engine, flow);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 4);
}

TEST_CASE("Carnage discards when played and exhausts when left in hand", "[card][ironclad][carnage][unit]") {
    auto playedFx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    auto carnage = createCard(CardId::CARNAGE);
    playedFx.engine.combatState->hand = {carnage};
    REQUIRE(PlayerActions::playCard(playedFx.engine, playedFx.flow, carnage, playedFx.engine.combatState->monsters[0]));
    REQUIRE(playedFx.engine.combatState->monsters[0]->current_hp == 80);
    REQUIRE(playedFx.engine.combatState->discardPile.size() == 1);
    REQUIRE(playedFx.engine.combatState->exhaustPile.empty());

    auto heldFx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 100));
    heldFx.engine.combatState->hand = {createCard(CardId::CARNAGE)};
    PlayerActions::endTurn(heldFx.engine, heldFx.flow);
    TestHelpers::advanceCombatToPhase(heldFx.engine, heldFx.flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(heldFx.engine.combatState->exhaustPile.size() == 1);
    REQUIRE(heldFx.engine.combatState->exhaustPile[0]->cardId == CardId::CARNAGE);
}

TEST_CASE("Immolate damages all living enemies and adds a Burn to discard", "[card][ironclad][immolate][unit]") {
    auto fx = TestHelpers::makeReadyCombat({
        std::make_shared<Monster>("M1", 50),
        std::make_shared<Monster>("M2", 50),
    });
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto immolate = createCard(CardId::IMMOLATE);
    engine.combatState->hand = {immolate};

    REQUIRE(PlayerActions::playCard(engine, flow, immolate, nullptr));
    REQUIRE(engine.combatState->monsters[0]->current_hp == 29);
    REQUIRE(engine.combatState->monsters[1]->current_hp == 29);
    REQUIRE(engine.combatState->discardPile.size() == 2);
    REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::BURN);
    REQUIRE(engine.combatState->discardPile[1]->cardId == CardId::IMMOLATE);
}

TEST_CASE("SwordBoomerang hits multiple times and interacts with CurlUp", "[card][ironclad][sword_boomerang][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Louse", 50));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto m = engine.combatState->monsters[0];
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        m, m, createPower(PowerId::CURL_UP, 5)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    auto boom = createCard(CardId::SWORD_BOOMERANG);
    engine.combatState->hand = {boom};
    REQUIRE(PlayerActions::playCard(engine, flow, boom, nullptr));

    // 原版 CurlUp 使用 addToBot：3 段 3 伤全部结算完后才获得格挡并移除
    REQUIRE(m->current_hp == 41);
    REQUIRE(m->block == 5);
    REQUIRE(m->getPower(PowerId::CURL_UP) == nullptr);
}

TEST_CASE("Ironclad exhaust, draw, and status synergies", "[card][ironclad][exhaust][unit]") {
    SECTION("FeelNoPain, DarkEmbrace, and Sentinel trigger on FiendFire exhaustion") {
        auto m = std::make_shared<Monster>("Target", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        combat.drawPile = {createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE)};

        auto fnp = createCard(CardId::FEEL_NO_PAIN);
        auto de = createCard(CardId::DARK_EMBRACE);
        auto ff = createCard(CardId::FIEND_FIRE);
        auto sentinel = createCard(CardId::SENTINEL);
        auto defend = createCard(CardId::DEFEND);
        combat.hand = {fnp, de, ff, sentinel, defend};
        p->resetEnergy(10);

        // Frail 不应削弱 FeelNoPain 的裸格挡
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, p, createPower(PowerId::FRAIL, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(PlayerActions::playCard(engine, flow, fnp, p));
        REQUIRE(PlayerActions::playCard(engine, flow, de, p));
        int energyBefore = p->getEnergy();
        REQUIRE(PlayerActions::playCard(engine, flow, ff, m));

        // 消耗 Sentinel + Defend + FiendFire 本身 = 3 次消耗（9 裸甲、抽 3 张、哨卫回 2 费、恶魔之焰 2 段 7 伤）
        REQUIRE(m->current_hp == 86);
        REQUIRE(p->block == 9);
        REQUIRE(p->getEnergy() == energyBefore - 2 + 2);
        REQUIRE(combat.exhaustPile.size() == 3);
        REQUIRE(combat.hand.size() == 3);
    }

    SECTION("SecondWind and SeverSoul exhaust only non-Attacks; BurningPact selects then draws") {
        auto m = std::make_shared<Monster>("Target", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        p->resetEnergy(10);
        combat.drawPile = {createCard(CardId::STRIKE), createCard(CardId::STRIKE)};

        auto sw = createCard(CardId::SECOND_WIND);
        auto keepStrike = createCard(CardId::STRIKE);
        auto wound = createCard(CardId::WOUND);
        auto defend = createCard(CardId::DEFEND);
        combat.hand = {sw, keepStrike, wound, defend};
        REQUIRE(PlayerActions::playCard(engine, flow, sw, p));
        REQUIRE(p->block == 10);
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.hand[0] == keepStrike);
        REQUIRE(combat.exhaustPile.size() == 2);

        auto pact = createCard(CardId::BURNING_PACT);
        combat.hand.push_back(pact);
        REQUIRE(PlayerActions::playCard(engine, flow, pact, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(combat.currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(combat.exhaustPile.size() == 3);
        REQUIRE(combat.hand.size() == 2);
    }

    SECTION("Evolve draws only on Status while FireBreathing damages on Status and Curse") {
        auto m1 = std::make_shared<Monster>("M1", 50);
        auto m2 = std::make_shared<Monster>("M2", 50);
        auto fx = TestHelpers::makeReadyCombat({m1, m2});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        p->resetEnergy(10);

        auto evolve = createCard(CardId::EVOLVE);
        auto fb = createCard(CardId::FIRE_BREATHING);
        combat.hand = {evolve, fb};
        REQUIRE(PlayerActions::playCard(engine, flow, evolve, p));
        REQUIRE(PlayerActions::playCard(engine, flow, fb, p));

        // 牌堆顶依次为 Injury(诅咒) -> Strike(普通) -> Wound(状态)：仅抽 1 张时，先抽 Injury 不触发 Evolve 但触发 FireBreathing
        combat.drawPile = {createCard(CardId::STRIKE), createCard(CardId::WOUND), createCard(CardId::INJURY)};
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(1));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(m1->current_hp == 44);
        REQUIRE(m2->current_hp == 44);

        // 再抽 1 张命中 Wound：同时触发 FireBreathing（再打 6）和 Evolve（再抽 Strike）
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(1));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(combat.hand.size() == 3);
        REQUIRE(m1->current_hp == 38);
        REQUIRE(m2->current_hp == 38);
    }

    SECTION("Exhuming a Wound does not trigger Evolve or FireBreathing") {
        auto m1 = std::make_shared<Monster>("M1", 50);
        auto m2 = std::make_shared<Monster>("M2", 50);
        auto fx = TestHelpers::makeReadyCombat({m1, m2});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        p->resetEnergy(10);

        auto evolve = createCard(CardId::EVOLVE);
        auto fb = createCard(CardId::FIRE_BREATHING);
        combat.hand = {evolve, fb};
        REQUIRE(PlayerActions::playCard(engine, flow, evolve, p));
        REQUIRE(PlayerActions::playCard(engine, flow, fb, p));

        auto wound = createCard(CardId::WOUND);
        auto exhume = createCard(CardId::EXHUME);
        combat.drawPile = {createCard(CardId::STRIKE)};
        combat.exhaustPile = {wound};
        combat.hand = {exhume};

        REQUIRE(PlayerActions::playCard(engine, flow, exhume, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(combat.currentPhase == StatePhase::PLAYING_CARD);

        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.hand[0] == wound);
        REQUIRE(combat.drawPile.size() == 1);
        REQUIRE(m1->current_hp == 50);
        REQUIRE(m2->current_hp == 50);
    }

    SECTION("BattleTrance draws 3 then blocks further draws until turn end unless blocked by Artifact") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        combat.drawPile = {
            createCard(CardId::STRIKE), createCard(CardId::STRIKE),
            createCard(CardId::STRIKE), createCard(CardId::STRIKE),
            createCard(CardId::STRIKE)
        };
        auto bt = createCard(CardId::BATTLE_TRANCE);
        combat.hand = {bt};

        REQUIRE(PlayerActions::playCard(engine, flow, bt, nullptr));
        REQUIRE(combat.hand.size() == 3);
        REQUIRE(p->getPower(PowerId::NO_DRAW) != nullptr);

        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(2));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(combat.hand.size() == 3);

        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        REQUIRE(p->getPower(PowerId::NO_DRAW) == nullptr);
    }
}
