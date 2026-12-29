#include <catch_amalgamated.hpp>
#include "src/action/CombatActions.h"
#include "src/action/RunActions.h"
#include "src/core/Queries.h"
#include "src/engine/GameEngine.h"
#include "src/flow/RunFlow.h"
#include "src/relic/AbstractRelic.h"
#include "src/relic/Relics.h"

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

void enterFirstCombat(GameEngine& engine, RunFlow& flow) {
    auto node = flow.getReachableNodes(*engine.runState).front();
    REQUIRE(flow.enterNode(engine, node.x, node.y));
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);
    engine.combatState->enableLogging = false;
}

void advanceToNextCombat(GameEngine& engine, RunFlow& flow) {
    // 跳过非战斗房间，保证第二场战斗走真实 RunFlow 地图流转
    for (int step = 0; step < 30 && engine.runState->phase != RunPhase::COMBAT; ++step) {
        auto& run = *engine.runState;
        switch (run.phase) {
            case RunPhase::REWARD:
                REQUIRE(RunActions::leaveReward(engine));
                break;
            case RunPhase::REST:
                REQUIRE(RunActions::restHeal(engine));
                break;
            case RunPhase::TREASURE:
                REQUIRE(RunActions::openChest(engine));
                break;
            case RunPhase::SHOP:
                REQUIRE(RunActions::leaveShop(engine));
                break;
            case RunPhase::EVENT: {
                REQUIRE(run.eventCtx.has_value());
                int pick = -1;
                for (size_t i = 0; i < run.eventCtx->options.size(); ++i) {
                    if (run.eventCtx->options[i].enabled) {
                        pick = static_cast<int>(i);
                        break;
                    }
                }
                REQUIRE(pick >= 0);
                REQUIRE(flow.chooseEventOption(engine, pick));
                break;
            }
            case RunPhase::DECK_SELECT: {
                REQUIRE(run.deckSelectCtx.has_value());
                std::vector<int> choices;
                for (int i = 0; i < run.deckSelectCtx->minSelection; ++i) {
                    choices.push_back(i);
                }
                REQUIRE(RunActions::completeDeckSelect(engine, choices));
                break;
            }
            case RunPhase::MAP: {
                auto reachable = flow.getReachableNodes(run);
                REQUIRE_FALSE(reachable.empty());
                MapCoord chosen = reachable.front();
                for (const auto& coord : reachable) {
                    if (run.map[coord.y][coord.x].type == NodeType::MONSTER) {
                        chosen = coord;
                        break;
                    }
                }
                REQUIRE(flow.enterNode(engine, chosen.x, chosen.y));
                break;
            }
            default:
                FAIL("Unexpected phase while advancing to next combat");
        }
    }
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);
    engine.combatState->enableLogging = false;
}

void resolveCombatToEnd(GameEngine& engine, RunFlow& flow) {
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);

    for (auto& monster : engine.combatState->monsters) {
        monster->current_hp = 1;
        monster->block = 0;
        monster->clearPowers(engine);
    }

    auto targets = engine.combatState->monsters;
    for (auto& m : targets) {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, m, 999, DamageType::THORNS));
    }
    for (int i = 0; i < 40 && engine.runState->phase == RunPhase::COMBAT; ++i) {
        flow.tick(engine);
    }
    REQUIRE(engine.runState->phase != RunPhase::COMBAT);
}

void tickCombatToEnd(GameEngine& engine, RunFlow& flow) {
    for (int i = 0; i < 40 && engine.runState->phase == RunPhase::COMBAT; ++i) {
        flow.tick(engine);
    }
    REQUIRE(engine.runState->phase != RunPhase::COMBAT);
}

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
            m->current_hp = 1;
            m->block = 0;
            m->clearPowers(engine);
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                player, m, 999, DamageType::THORNS));
        }
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            targets.front(), player, 999, DamageType::THORNS));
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
        for (auto& m : engine.combatState->monsters) {
            m->isEscaped = true;
            m->current_hp = 10;
        }
        engine.combatState->hasKilledMonster = false;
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
