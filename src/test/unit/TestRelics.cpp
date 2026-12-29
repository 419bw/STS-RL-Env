#include <catch_amalgamated.hpp>
#include <cmath>
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/action/PowerActions.h"
#include "src/action/RunActions.h"
#include "src/action/TurnActions.h"
#include "src/card/Cards.h"
#include "src/character/Monsters.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/flow/RunFlow.h"
#include "src/power/Powers.h"
#include "src/potion/Potions.h"
#include "src/relic/AbstractRelic.h"
#include "src/relic/Relics.h"

#include "src/test/TestHelpers.h"

using TestHelpers::advanceToNextCombat;
using TestHelpers::enterFirstCombat;
using TestHelpers::resolveCombatToEnd;
using TestHelpers::tickCombatToEnd;

namespace {

class TestHealModifierRelic final : public AbstractRelic {
public:
    enum class Mode { BlockAll, ScaleOnePointFive };

    explicit TestHealModifierRelic(Mode mode)
        : AbstractRelic(mode == Mode::BlockAll ? "TestBlockHeal" : "TestScaleHeal"), mode_(mode) {}

    void onQuery(HealAmountQuery& query) override {
        if (!query.target || query.target != getOwner()) {
            return;
        }
        if (mode_ == Mode::BlockAll) {
            query.amount = 0;
        } else {
            query.amount = static_cast<int>(query.amount * 1.5f);
        }
    }

private:
    Mode mode_;
};

}  // namespace

TEST_CASE("BurningBlood contract across combat outcomes and healing pipeline", "[relic][burning_blood][unit]") {
    const std::string bbName = getRelicDef(RelicId::BURNING_BLOOD).name;
    const int healAmount = kBurningBloodParams.healAmount;

    SECTION("Ironclad starts with BurningBlood and re-starting run does not duplicate subscription") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 79, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        REQUIRE(engine.runState->player->getRelicCount() == 1);
        REQUIRE(engine.runState->player->hasRelic(bbName));

        engine.runState->player->current_hp = 50;
        enterFirstCombat(engine, flow);
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 50 + healAmount);

        // 重开新局应清空旧 EventBus 订阅，仅保留 1 份燃烧之血效果
        flow.startNewRun(engine, 80, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;
        REQUIRE(engine.runState->player->getRelicCount() == 1);
        REQUIRE(engine.runState->player->hasRelic(bbName));

        engine.runState->player->current_hp = 60;
        enterFirstCombat(engine, flow);
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 60 + healAmount);
    }

    SECTION("Persists across consecutive combats in the same run") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 81, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        engine.runState->player->current_hp = 50;
        enterFirstCombat(engine, flow);
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 50 + healAmount);
        REQUIRE(engine.runState->phase == RunPhase::REWARD);

        advanceToNextCombat(engine, flow);
        REQUIRE(engine.runState->player->hasRelic(bbName));
        engine.runState->player->current_hp = 40;
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 40 + healAmount);
    }

    SECTION("Clamps healing to max HP and does not overflow at full HP") {
        struct Case { int startHp; int expectedHp; };
        for (const auto& tc : {Case{78, 80}, Case{80, 80}}) {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 82, 0, CharacterId::IRONCLAD);
            engine.runState->enableLogging = false;

            REQUIRE(engine.runState->player->max_hp == 80);
            engine.runState->player->current_hp = tc.startHp;
            enterFirstCombat(engine, flow);
            resolveCombatToEnd(engine, flow);
            REQUIRE(engine.runState->player->current_hp == tc.expectedHp);
        }
    }

    SECTION("Does not heal or revive when player dies") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 83, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        engine.runState->player->current_hp = 10;
        enterFirstCombat(engine, flow);
        auto player = engine.combatState->player;
        auto monster = engine.combatState->monsters.front();
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 999, DamageType::THORNS));
        tickCombatToEnd(engine, flow);

        REQUIRE(engine.runState->phase == RunPhase::RUN_OVER);
        REQUIRE_FALSE(engine.runState->isVictory);
        REQUIRE(engine.runState->player->current_hp == 0);
    }

    SECTION("Does not heal or revive on mutual kill") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 84, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        engine.runState->player->current_hp = 10;
        enterFirstCombat(engine, flow);
        auto player = engine.combatState->player;
        auto targets = engine.combatState->monsters;
        for (auto& m : targets) {
            engine.actionManager.addAction(std::make_unique<LoseHpAction>(m, 999));
        }
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 999));
        tickCombatToEnd(engine, flow);

        REQUIRE(engine.runState->phase == RunPhase::RUN_OVER);
        REQUIRE_FALSE(engine.runState->isVictory);
        REQUIRE(engine.runState->player->current_hp == 0);
    }

    SECTION("Still heals when all monsters escape (matches vanilla onVictory)") {
        // 原版 BurningBlood.onVictory() 仅判定 player.currentHealth > 0，不检查怪物是否逃跑
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 85, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        engine.runState->player->current_hp = 50;
        enterFirstCombat(engine, flow);
        auto targets = engine.combatState->monsters;
        for (auto& m : targets) {
            engine.actionManager.addAction(std::make_unique<EscapeAction>(m));
        }
        tickCombatToEnd(engine, flow);

        REQUIRE(engine.runState->phase == RunPhase::MAP);
        REQUIRE_FALSE(engine.runState->lastCombatEarnedReward);
        REQUIRE(engine.runState->player->current_hp == 50 + healAmount);
    }

    SECTION("Stops triggering after relic is removed") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 86, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;

        engine.runState->player->clearRelics(engine);
        REQUIRE(engine.runState->player->getRelicCount() == 0);

        engine.runState->player->current_hp = 50;
        enterFirstCombat(engine, flow);
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 50);
    }

    SECTION("Routes healing through HealAmountQuery") {
        SECTION("Blocked when query zeroes heal amount (e.g. Mark of the Bloom)") {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 87, 0, CharacterId::IRONCLAD);
            engine.runState->enableLogging = false;
            engine.runState->player->addRelic(
                std::make_shared<TestHealModifierRelic>(TestHealModifierRelic::Mode::BlockAll), engine);

            engine.runState->player->current_hp = 50;
            enterFirstCombat(engine, flow);
            resolveCombatToEnd(engine, flow);
            REQUIRE(engine.runState->player->current_hp == 50);
        }

        SECTION("Scaled when query amplifies heal amount (e.g. Magic Flower)") {
            GameEngine engine;
            RunFlow flow;
            flow.startNewRun(engine, 88, 0, CharacterId::IRONCLAD);
            engine.runState->enableLogging = false;
            engine.runState->player->addRelic(
                std::make_shared<TestHealModifierRelic>(TestHealModifierRelic::Mode::ScaleOnePointFive), engine);

            engine.runState->player->current_hp = 50;
            enterFirstCombat(engine, flow);
            resolveCombatToEnd(engine, flow);
            REQUIRE(engine.runState->player->current_hp == 50 + static_cast<int>(healAmount * 1.5f));
        }
    }
}

TEST_CASE("RunicDome hides enemy intents without altering monster execution", "[relic][runic_dome][unit]") {
    auto fx = TestHelpers::makeReadyCombat(createMonster(MonsterId::JAW_WORM, 0), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto worm = engine.combatState->monsters[0];
    auto p = engine.combatState->player;
    int initHp = p->current_hp;

    REQUIRE(worm->getVisibleIntent(*engine.combatState).visible);
    p->addRelic(createRelic(RelicId::RUNIC_DOME), engine);
    REQUIRE_FALSE(p->canSeeEnemyIntents());
    REQUIRE_FALSE(worm->getVisibleIntent(*engine.combatState).visible);
    REQUIRE(worm->getRealIntent().type == IntentType::ATTACK);

    int expectedDmg = worm->getRealIntent().base_damage;
    PlayerActions::endTurn(engine, flow);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(p->current_hp == initHp - expectedDmg);
}

TEST_CASE("OddMushroom reduces incoming vulnerable damage via DamageAction", "[relic][odd_mushroom][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Attacker", 50));
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto p = engine.combatState->player;
    auto m = engine.combatState->monsters[0];
    p->addRelic(createRelic(RelicId::ODD_MUSHROOM), engine);

    int initHp = p->current_hp;
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        m, p, createPower(PowerId::VULNERABLE, 2)));
    engine.actionManager.addAction(std::make_unique<DamageAction>(m, p, 10, DamageType::ATTACK));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(p->current_hp == initHp - 12);
}

TEST_CASE("GoldenIdol boosts claimed combat reward gold by 25 percent", "[relic][golden_idol][unit]") {
    GameEngine engine;
    RunFlow flow;
    flow.startNewRun(engine, 123, 0, CharacterId::IRONCLAD);
    engine.runState->enableLogging = false;
    enterFirstCombat(engine, flow);
    resolveCombatToEnd(engine, flow);
    REQUIRE(engine.runState->phase == RunPhase::REWARD);
    int baseGold = engine.runState->rewardCtx->gold;
    int goldBefore = engine.runState->gold;

    engine.runState->player->addRelic(createRelic(RelicId::GOLDEN_IDOL), engine);
    REQUIRE(RunActions::claimGold(engine));
    REQUIRE(engine.runState->gold == goldBefore + static_cast<int>(std::round(baseGold * 1.25f)));
}

TEST_CASE("Ironclad relics handle multipliers, exhaust, debuff chains, and HP loss", "[relic][ironclad][unit]") {
    SECTION("PaperFrog boosts player->enemy Vulnerable to 1.75x without affecting enemy->player") {
        auto m = std::make_shared<Monster>("Enemy", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::PAPER_FROG), engine);
        int initHp = p->current_hp;

        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, m, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.addAction(std::make_unique<DamageAction>(p, m, 10, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, p, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.addAction(std::make_unique<DamageAction>(m, p, 10, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(m->current_hp == 83);
        REQUIRE(p->current_hp == initHp - 15);
    }

    SECTION("CharonsAshes damages all living monsters through block on exhaust") {
        auto m1 = std::make_shared<Monster>("M1", 30);
        auto m2 = std::make_shared<Monster>("M2", 30);
        auto m3 = std::make_shared<Monster>("M3", 30);
        auto fx = TestHelpers::makeReadyCombat({m1, m2, m3});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        engine.combatState->player->addRelic(createRelic(RelicId::CHARONS_ASHES), engine);
        auto card = createCard(CardId::STRIKE);
        engine.combatState->hand.push_back(card);

        engine.actionManager.addAction(std::make_unique<GainBlockAction>(m1, 2));
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(m3, 99));
        engine.actionManager.addAction(std::make_unique<SpecificCardExhaustAction>(card));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(m1->block == 0);
        REQUIRE(m1->current_hp == 29);
        REQUIRE(m2->current_hp == 27);
        REQUIRE(m3->isDead());
    }

    SECTION("ChampionsBelt applies Weak only when Vulnerable is not blocked by Artifact") {
        auto m1 = std::make_shared<Monster>("NoArt", 50);
        auto m2 = std::make_shared<Monster>("HasArt", 50);
        auto fx = TestHelpers::makeReadyCombat({m1, m2});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::CHAMPIONS_BELT), engine);

        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m2, m2, createPower(PowerId::ARTIFACT, 1)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, m1, createPower(PowerId::VULNERABLE, 1)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, m2, createPower(PowerId::VULNERABLE, 1)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(m1->getPower(PowerId::WEAK)->getAmount() == 1);
        REQUIRE(m2->getPower(PowerId::VULNERABLE) == nullptr);
        REQUIRE(m2->getPower(PowerId::WEAK) == nullptr);
    }

    SECTION("SelfFormingClay stacks next-turn block and RunicCube draws on HP loss") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::SELF_FORMING_CLAY), engine);
        p->addRelic(createRelic(RelicId::RUNIC_CUBE), engine);
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));

        int handBefore = static_cast<int>(engine.combatState->hand.size());
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(p, 2));
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(p, 3));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(static_cast<int>(engine.combatState->hand.size()) == handBefore + 2);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(p->block == 6);
    }

    SECTION("Brimstone grants +2 Strength to player and +1 to living monsters each turn") {
        auto m1 = std::make_shared<Monster>("M1", 50);
        auto fx = TestHelpers::makeReadyCombat(m1);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::BRIMSTONE), engine);

        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);
        REQUIRE(m1->getPower(PowerId::STRENGTH)->getAmount() == 1);
    }
}

TEST_CASE("Shared relics preserve turn-1 bonuses, queries, and Orichalcum stacking", "[relic][shared][unit]") {
    SECTION("Anchor and Lantern survive turn-1 block clear and energy recharge") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 200, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;
        engine.runState->player->addRelic(createRelic(RelicId::ANCHOR), engine);
        engine.runState->player->addRelic(createRelic(RelicId::LANTERN), engine);
        engine.runState->player->addRelic(createRelic(RelicId::ICE_CREAM), engine);

        enterFirstCombat(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow.getCombatFlow(), BattlePhase::PLAYER_ACTION);
        auto p = engine.combatState->player;
        REQUIRE(p->block == 10);
        REQUIRE(p->getEnergy() == 4);

        // IceCream 跨回合保留剩余能量（4 + 3 = 7）
        PlayerActions::endTurn(engine, flow.getCombatFlow());
        TestHelpers::advanceCombatToPhase(engine, flow.getCombatFlow(), BattlePhase::PLAYER_ACTION);
        REQUIRE(p->getEnergy() == 7);
    }

    SECTION("Calipers decays block by 15 instead of clearing to 0") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::CALIPERS), engine);

        engine.actionManager.addAction(std::make_unique<GainBlockAction>(p, 25));
        engine.actionManager.executeUntilBlocked(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(p->block == 10);
    }

    SECTION("Orichalcum grants 6 block at 0 block and stacks with Metallicize") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::ORICHALCUM), engine);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::METALLICIZE, 3)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        PlayerActions::endTurn(engine, flow);
        flow.tick(engine);
        REQUIRE(p->block == 9);
    }

    SECTION("Non-card block ignores Agility and Frail while Defend applies them") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(createRelic(RelicId::ORICHALCUM), engine);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::AGILITY, 4)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::FRAIL, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        // Defend: (5 + 4) * 0.75 = 6.75 -> 6
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand.push_back(defend);
        REQUIRE(PlayerActions::playCard(engine, flow, defend, p));
        REQUIRE(p->block == 6);

        // BlockPotion: 固定 12（不吃敏捷与脆弱）
        auto pot = createPotion(PotionId::BLOCK_POTION);
        REQUIRE(RunActions::obtainPotion(engine, pot));
        REQUIRE(PlayerActions::usePotion(engine, flow, pot, p));
        REQUIRE(p->block == 18);

        // Orichalcum: 回合末 0 甲固定 6（不吃敏捷与脆弱），且先于 Burn 生效挡住灼伤
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(p->block == 0);
        int hpBeforeBurn = p->current_hp;
        engine.combatState->hand.push_back(createCard(CardId::BURN));
        PlayerActions::endTurn(engine, flow);
        flow.tick(engine);
        REQUIRE(p->current_hp == hpBeforeBurn);
        REQUIRE(p->block == 4);
    }

    SECTION("MarkOfTheBloom blocks BurningBlood post-combat heal") {
        GameEngine engine;
        RunFlow flow;
        flow.startNewRun(engine, 201, 0, CharacterId::IRONCLAD);
        engine.runState->enableLogging = false;
        engine.runState->player->addRelic(createRelic(RelicId::MARK_OF_THE_BLOOM), engine);
        engine.runState->player->current_hp = 50;

        enterFirstCombat(engine, flow);
        resolveCombatToEnd(engine, flow);
        REQUIRE(engine.runState->player->current_hp == 50);
    }
}
