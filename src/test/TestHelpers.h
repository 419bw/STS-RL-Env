#pragma once

#include <catch_amalgamated.hpp>
#include <memory>
#include <vector>
#include "src/action/CombatActions.h"
#include "src/action/PlayerActions.h"
#include "src/action/RunActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/flow/RunFlow.h"
#include "src/rules/BasicRules.h"

namespace TestHelpers {

inline void startSilentRun(GameEngine& engine,
                           RunFlow& flow,
                           unsigned int seed = 1337,
                           int ascensionLevel = 0,
                           CharacterId characterId = CharacterId::IRONCLAD) {
    flow.startNewRun(engine, seed, ascensionLevel, characterId);
    engine.runState->enableLogging = false;
}

inline void advanceCombatToPhase(GameEngine& engine,
                                 CombatFlow& flow,
                                 BattlePhase target,
                                 int maxTicks = 50) {
    for (int i = 0; i < maxTicks && flow.getCurrentPhase() != target; ++i) {
        if (flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION) {
            PlayerActions::endTurn(engine, flow);
        }
        flow.tick(engine);
    }
}

struct CombatFixture {
    GameEngine engine;
    CombatFlow flow;
};

inline CombatFixture makeReadyCombat(std::vector<std::shared_ptr<Monster>> monsters,
                                     unsigned int seed = 42) {
    CombatFixture fx;
    fx.engine.startNewRun(seed);
    fx.engine.runState->enableLogging = false;
    fx.engine.startCombat(std::move(monsters));
    fx.engine.combatState->enableLogging = false;
    BasicRules::registerRules(fx.engine);
    advanceCombatToPhase(fx.engine, fx.flow, BattlePhase::PLAYER_ACTION, 10);
    REQUIRE(fx.flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION);
    REQUIRE(fx.engine.combatState->currentPhase == StatePhase::PLAYING_CARD);
    REQUIRE(fx.engine.combatState->isPlayerTurn);
    return fx;
}

inline CombatFixture makeReadyCombat(std::shared_ptr<Monster> monster,
                                     unsigned int seed = 42) {
    std::vector<std::shared_ptr<Monster>> list;
    list.push_back(std::move(monster));
    return makeReadyCombat(std::move(list), seed);
}

inline const MapNode* findMapNode(const MapData& map, int x, int y) {
    if (y < 0 || y >= static_cast<int>(map.size())) {
        return nullptr;
    }
    for (const auto& node : map[y]) {
        if (node.x == x) {
            return &node;
        }
    }
    return nullptr;
}

inline void enterFirstCombat(GameEngine& engine, RunFlow& flow) {
    auto reachable = flow.getReachableNodes(*engine.runState);
    REQUIRE_FALSE(reachable.empty());
    auto node = reachable.front();
    REQUIRE(flow.enterNode(engine, node.x, node.y));
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);
    engine.combatState->enableLogging = false;
}

inline void driveNonCombatPhase(GameEngine& engine, RunFlow& flow, bool claimRewards = true) {
    auto& run = *engine.runState;
    switch (run.phase) {
        case RunPhase::REWARD:
            if (claimRewards && run.rewardCtx) {
                if (run.rewardCtx->gold > 0 && !run.rewardCtx->goldClaimed) {
                    REQUIRE(RunActions::claimGold(engine));
                }
                if (run.rewardCtx->relic != RelicId::NONE && !run.rewardCtx->relicClaimed) {
                    REQUIRE(RunActions::claimRelic(engine));
                }
                if (!run.rewardCtx->cardClaimed) {
                    REQUIRE(RunActions::pickRewardCard(engine, run.rewardCtx->cardChoices.empty() ? -1 : 0));
                }
            }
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
        default:
            FAIL("Unexpected non-combat phase");
    }
}

inline void advanceToNextCombat(GameEngine& engine, RunFlow& flow, int maxSteps = 30) {
    for (int step = 0; step < maxSteps && engine.runState->phase != RunPhase::COMBAT; ++step) {
        auto& run = *engine.runState;
        if (run.phase == RunPhase::MAP) {
            auto reachable = flow.getReachableNodes(run);
            REQUIRE_FALSE(reachable.empty());
            MapCoord chosen = reachable.front();
            for (const auto& coord : reachable) {
                const MapNode* node = findMapNode(run.map, coord.x, coord.y);
                if (node && node->type == NodeType::MONSTER) {
                    chosen = coord;
                    break;
                }
            }
            REQUIRE(flow.enterNode(engine, chosen.x, chosen.y));
        } else {
            driveNonCombatPhase(engine, flow, false);
        }
    }
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);
    engine.combatState->enableLogging = false;
}

inline void tickCombatToEnd(GameEngine& engine, RunFlow& flow, int maxTicks = 40) {
    for (int i = 0; i < maxTicks && engine.runState->phase == RunPhase::COMBAT; ++i) {
        flow.tick(engine);
    }
    REQUIRE(engine.runState->phase != RunPhase::COMBAT);
}

inline void resolveCombatToEnd(GameEngine& engine, RunFlow& flow) {
    REQUIRE(engine.runState->phase == RunPhase::COMBAT);
    REQUIRE(engine.combatState != nullptr);
    engine.combatState->enableLogging = false;

    auto targets = engine.combatState->monsters;
    for (auto& m : targets) {
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(m, 999));
    }
    tickCombatToEnd(engine, flow);
}

}  // namespace TestHelpers
