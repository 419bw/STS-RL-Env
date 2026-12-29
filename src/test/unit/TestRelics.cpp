#include <catch_amalgamated.hpp>
#include <cmath>
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/action/RunActions.h"
#include "src/action/TurnActions.h"
#include "src/character/Monsters.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/flow/RunFlow.h"
#include "src/power/Powers.h"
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
