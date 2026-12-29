#include <catch_amalgamated.hpp>
#include <string>
#include "src/test/TestHelpers.h"

namespace {

std::string serializePile(const std::vector<std::shared_ptr<AbstractCard>>& pile) {
    std::string result;
    for (const auto& card : pile) {
        result += card->id + ",";
    }
    return result;
}

bool combatStatesIdentical(const CombatState& a, const CombatState& b) {
    if (a.turnCount != b.turnCount ||
        a.player->current_hp != b.player->current_hp ||
        a.player->block != b.player->block ||
        a.player->getEnergy() != b.player->getEnergy() ||
        a.monsters.size() != b.monsters.size()) {
        return false;
    }
    for (size_t i = 0; i < a.monsters.size(); ++i) {
        const auto& ia = a.monsters[i]->getRealIntent();
        const auto& ib = b.monsters[i]->getRealIntent();
        if (a.monsters[i]->current_hp != b.monsters[i]->current_hp ||
            a.monsters[i]->block != b.monsters[i]->block ||
            ia.type != ib.type ||
            ia.base_damage != ib.base_damage ||
            ia.hit_count != ib.hit_count ||
            ia.effect_value != ib.effect_value) {
            return false;
        }
    }
    return serializePile(a.drawPile) == serializePile(b.drawPile) &&
           serializePile(a.hand) == serializePile(b.hand) &&
           serializePile(a.discardPile) == serializePile(b.discardPile) &&
           serializePile(a.exhaustPile) == serializePile(b.exhaustPile);
}

void stepSimpleCombat(GameEngine& engine, RunFlow& flow) {
    if (engine.runState->phase != RunPhase::COMBAT || !engine.combatState) return;
    flow.tick(engine);
    if (engine.runState->phase != RunPhase::COMBAT || !engine.combatState) return;

    auto& combatFlow = flow.getCombatFlow();
    if (combatFlow.getCurrentPhase() == BattlePhase::PLAYER_ACTION &&
        engine.actionManager.isQueueEmpty()) {
        auto& state = *engine.combatState;
        auto target = state.monsters.empty() ? nullptr : state.monsters.front();
        if (!state.hand.empty() && target && !target->isDead() &&
            state.player->hasEnoughEnergy(state.hand[0]->getEffectiveCost())) {
            PlayerActions::playCard(engine, flow.getCombatFlow(), state.hand[0], target);
        } else {
            PlayerActions::endTurn(engine, flow.getCombatFlow());
        }
    }
}

void requireRngStreamsEqual(RandomManager& a, RandomManager& b) {
    REQUIRE(a.monsterRng() == b.monsterRng());
    REQUIRE(a.mapRng() == b.mapRng());
    REQUIRE(a.eventRng() == b.eventRng());
    REQUIRE(a.merchantRng() == b.merchantRng());
    REQUIRE(a.cardRng() == b.cardRng());
    REQUIRE(a.treasureRng() == b.treasureRng());
    REQUIRE(a.relicRng() == b.relicRng());
    REQUIRE(a.potionRng() == b.potionRng());
    REQUIRE(a.monsterHpRng() == b.monsterHpRng());
    REQUIRE(a.aiRng() == b.aiRng());
    REQUIRE(a.shuffleRng() == b.shuffleRng());
    REQUIRE(a.cardRandomRng() == b.cardRandomRng());
    REQUIRE(a.miscRng() == b.miscRng());
}

}  // namespace

TEST_CASE("Identical seeds produce identical combat trajectories and different seeds diverge", "[determinism][unit]") {
    for (unsigned int seed : {0u, 42u, 1337u, 99999u}) {
        GameEngine e1, e2;
        RunFlow f1, f2;
        TestHelpers::startSilentRun(e1, f1, seed);
        TestHelpers::startSilentRun(e2, f2, seed);
        TestHelpers::enterFirstCombat(e1, f1);
        TestHelpers::enterFirstCombat(e2, f2);

        for (int tick = 0; tick < 30; ++tick) {
            stepSimpleCombat(e1, f1);
            stepSimpleCombat(e2, f2);
        }

        REQUIRE(e1.runState->phase == e2.runState->phase);
        if (e1.combatState && e2.combatState) {
            REQUIRE(combatStatesIdentical(*e1.combatState, *e2.combatState));
        }
    }

    GameEngine a, b;
    RunFlow fa, fb;
    TestHelpers::startSilentRun(a, fa, 42u);
    TestHelpers::startSilentRun(b, fb, 1337u);
    TestHelpers::enterFirstCombat(a, fa);
    TestHelpers::enterFirstCombat(b, fb);
    for (int i = 0; i < 6; ++i) {
        fa.tick(a);
        fb.tick(b);
    }
    std::string orderA = serializePile(a.combatState->hand) + serializePile(a.combatState->drawPile);
    std::string orderB = serializePile(b.combatState->hand) + serializePile(b.combatState->drawPile);
    REQUIRE((orderA != orderB || a.combatState->monsters[0]->max_hp != b.combatState->monsters[0]->max_hp));
}

TEST_CASE("Combat RNG consumption does not perturb RunState RNG streams", "[determinism][regression]") {
    GameEngine active, idle;
    RunFlow flowActive, flowIdle;
    TestHelpers::startSilentRun(active, flowActive, 42u);
    TestHelpers::startSilentRun(idle, flowIdle, 42u);
    TestHelpers::enterFirstCombat(active, flowActive);
    TestHelpers::enterFirstCombat(idle, flowIdle);

    // 仅在 active 中推进战斗并消耗战斗内 RNG 流（洗牌 / AI / 随机）
    for (int tick = 0; tick < 25 && active.runState->phase == RunPhase::COMBAT; ++tick) {
        stepSimpleCombat(active, flowActive);
    }

    requireRngStreamsEqual(active.runState->rng, idle.runState->rng);
}
