#include <catch_amalgamated.hpp>
#include <algorithm>
#include <vector>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/character/Monsters.h"
#include "src/intent/FixedBrain.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/action/Actions.h"
#include "src/action/PlayerActions.h"
#include "src/rules/BasicRules.h"
#include "src/generated/DataSchema.gen.h"

static void runToPhase(GameEngine& engine, CombatFlow& flow, BattlePhase target, int maxTicks = 50) {
    for (int i = 0; i < maxTicks && flow.getCurrentPhase() != target; ++i) {
        if (flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION) {
            PlayerActions::endTurn(engine, flow);
        }
        flow.tick(engine);
    }
}

TEST_CASE("CombatFlow visits all phases and ends on player death via endTurn", "[combatflow][integration]") {
    GameEngine engine;
    engine.startNewRun(42);
    for (int i = 0; i < 5; ++i) {
        engine.runState->masterDeck.push_back(createCard(CardId::STRIKE));
    }
    engine.startCombat(createMonster(MonsterId::JAW_WORM, 0));
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    std::vector<BattlePhase> visited;
    constexpr int maxTicks = 2000;
    int ticks = 0;

    while (ticks++ < maxTicks &&
           engine.combatState &&
           flow.getCurrentPhase() != BattlePhase::BATTLE_END) {
        BattlePhase cur = flow.getCurrentPhase();
        if (visited.empty() || visited.back() != cur) {
            visited.push_back(cur);
        }
        if (cur == BattlePhase::PLAYER_ACTION) {
            PlayerActions::endTurn(engine, flow);
        } else {
            flow.tick(engine);
        }
    }

    auto hasPhase = [&](BattlePhase p) {
        return std::find(visited.begin(), visited.end(), p) != visited.end();
    };

    REQUIRE(ticks <= maxTicks);
    REQUIRE(flow.getCurrentPhase() == BattlePhase::BATTLE_END);
    REQUIRE(engine.combatState->isPlayerDead == true);
    REQUIRE(engine.combatState->player->current_hp == 0);
    REQUIRE(engine.combatState->isMonsterDead == false);

    REQUIRE(hasPhase(BattlePhase::BATTLE_START));
    REQUIRE(hasPhase(BattlePhase::ROUND_START));
    REQUIRE(hasPhase(BattlePhase::PLAYER_TURN_START));
    REQUIRE(hasPhase(BattlePhase::PLAYER_ACTION));
    REQUIRE(hasPhase(BattlePhase::PLAYER_TURN_END));
    REQUIRE(hasPhase(BattlePhase::MONSTER_TURN_START));
    REQUIRE(hasPhase(BattlePhase::MONSTER_TURN));
    REQUIRE(hasPhase(BattlePhase::MONSTER_TURN_END));
    REQUIRE(hasPhase(BattlePhase::ROUND_END));
}

TEST_CASE("Mid-combat death does not overwrite BATTLE_END", "[combatflow][regression]") {
    GameEngine engine;
    engine.startNewRun(42);
    engine.runState->player->current_hp = 5;
    engine.runState->masterDeck.push_back(createCard(CardId::STRIKE));

    auto monster = createMonster(MonsterId::JAW_WORM, 0);
    monster->setBrain(std::make_shared<FixedBrain>(std::vector<Intent>{
        Intent(IntentType::ATTACK, 10, 1, 0, engine.runState->player)
    }));
    engine.startCombat(monster);
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    int extraMonsterTurnEnd = 0;
    int extraRoundEnd = 0;
    engine.eventBus.subscribe(EventType::PHASE_MONSTER_TURN_END, [&](GameEngine& eng, void*) -> bool {
        if (eng.combatState && eng.combatState->isPlayerDead) extraMonsterTurnEnd++;
        return true;
    });
    engine.eventBus.subscribe(EventType::PHASE_ROUND_END, [&](GameEngine& eng, void*) -> bool {
        if (eng.combatState && eng.combatState->isPlayerDead) extraRoundEnd++;
        return true;
    });

    CombatFlow flow;
    for (int i = 0; i < 20 && flow.getCurrentPhase() != BattlePhase::BATTLE_END; ++i) {
        if (flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION) {
            PlayerActions::endTurn(engine, flow);
        } else {
            flow.tick(engine);
        }
    }

    REQUIRE(flow.getCurrentPhase() == BattlePhase::BATTLE_END);
    REQUIRE(engine.combatState->isPlayerDead == true);
    REQUIRE(extraMonsterTurnEnd == 0);
    REQUIRE(extraRoundEnd == 0);
}

TEST_CASE("ON_MONSTER_DEATH fires once before clearPowers", "[combatflow][regression]") {
    GameEngine engine;
    engine.startNewRun(42);
    auto monster = std::make_shared<Monster>("Target", 10);
    engine.startCombat(monster);
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

    int deathEvents = 0;
    size_t powerCountDuringDeath = 0;
    engine.eventBus.subscribe(EventType::ON_MONSTER_DEATH, [&](GameEngine&, void* ctx) -> bool {
        if (ctx == monster.get()) {
            deathEvents++;
            powerCountDuringDeath = monster->getPowerCount();
        }
        return true;
    });

    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        engine.combatState->player, monster, createPower(PowerId::VULNERABLE, 2)));
    engine.actionManager.addAction(std::make_unique<DamageAction>(
        engine.combatState->player, monster, 10));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(deathEvents == 1);
    REQUIRE(powerCountDuringDeath == 1);
    REQUIRE(monster->getPowerCount() == 0);
}

TEST_CASE("Turn start decays block for both sides and recharges player energy", "[combatflow][regression]") {
    GameEngine engine;
    engine.startNewRun(42);
    auto monster = createMonster(MonsterId::JAW_WORM, 0);
    monster->setBrain(std::make_shared<FixedBrain>(std::vector<Intent>{
        Intent(IntentType::DEFEND, 0, 1, 7, {})
    }));
    engine.startCombat(monster);
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

    engine.combatState->player->spendEnergy(2);
    engine.actionManager.addAction(std::make_unique<GainBlockAction>(engine.combatState->player, 9));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->player->getEnergy() == 1);
    REQUIRE(engine.combatState->player->block == 9);

    PlayerActions::endTurn(engine, flow);
    runToPhase(engine, flow, BattlePhase::MONSTER_TURN_END);
    REQUIRE(monster->block == 7);

    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(engine.combatState->player->getEnergy() == engine.combatState->player->getMaxEnergy());
    REQUIRE(engine.combatState->player->block == 0);

    PlayerActions::endTurn(engine, flow);
    runToPhase(engine, flow, BattlePhase::MONSTER_TURN);
    REQUIRE(monster->block == 0);
}

TEST_CASE("PlayerActions::endTurn ignores calls outside idle PLAYER_ACTION", "[combatflow][unit]") {
    GameEngine engine;
    engine.startNewRun(42);
    engine.startCombat(createMonster(MonsterId::JAW_WORM, 0));
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

    engine.actionManager.addAction(std::make_unique<GainBlockAction>(engine.combatState->player, 1));
    PlayerActions::endTurn(engine, flow);
    REQUIRE(flow.getCurrentPhase() == BattlePhase::PLAYER_ACTION);

    engine.actionManager.executeUntilBlocked(engine, flow);
    PlayerActions::endTurn(engine, flow);
    REQUIRE(flow.getCurrentPhase() == BattlePhase::PLAYER_TURN_END);

    flow.tick(engine);
    REQUIRE(flow.getCurrentPhase() == BattlePhase::MONSTER_TURN_START);
    PlayerActions::endTurn(engine, flow);
    REQUIRE(flow.getCurrentPhase() == BattlePhase::MONSTER_TURN_START);
}

TEST_CASE("PlayerActions::playCard rejects invalid target with zero side effects", "[combatflow][regression]") {
    GameEngine engine;
    engine.startNewRun(42);
    auto monster = createMonster(MonsterId::JAW_WORM, 0);
    engine.startCombat(monster);
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);

    auto strike = createCard(CardId::STRIKE);
    engine.combatState->hand.push_back(strike);

    int onCardPlayingCount = 0;
    engine.eventBus.subscribe(EventType::ON_CARD_PLAYING, [&](GameEngine&, void*) -> bool {
        onCardPlayingCount++;
        return true;
    });

    std::shared_ptr<Character> invalidTarget;
    SECTION("null target") {
        invalidTarget = nullptr;
    }
    SECTION("dead target") {
        monster->current_hp = 0;
        invalidTarget = monster;
    }
    SECTION("player as enemy target") {
        invalidTarget = engine.combatState->player;
    }

    int energyBefore = engine.combatState->player->getEnergy();
    size_t handBefore = engine.combatState->hand.size();
    size_t limboBefore = engine.combatState->limbo.size();

    REQUIRE(PlayerActions::playCard(engine, flow, strike, invalidTarget) == false);
    REQUIRE(engine.combatState->player->getEnergy() == energyBefore);
    REQUIRE(engine.combatState->hand.size() == handBefore);
    REQUIRE(engine.combatState->limbo.size() == limboBefore);
    REQUIRE(onCardPlayingCount == 0);
}

TEST_CASE("createCard factory, upgrade, clone, and CombatState cleanup", "[data][regression]") {
    STATIC_REQUIRE(kDataSchemaHash != 0ULL);

    auto bash = createCard(CardId::BASH);
    REQUIRE(bash->color == CardColor::RED);
    REQUIRE(bash->cost == 2);
    REQUIRE(bash->stats().damage == 8);
    REQUIRE(bash->stats().magic == 2);

    bash->upgrade();
    auto bashCopy = bash->clone();
    REQUIRE(bashCopy->upgraded == true);
    REQUIRE(bashCopy->upgradeCount == 1);
    REQUIRE(bashCopy->stats().damage == 10);
    REQUIRE(bashCopy->stats().magic == 3);

    auto ww = createCard(CardId::WHIRLWIND);
    REQUIRE(ww->cost == -1);
    REQUIRE(ww->targetType == CardTarget::ALL_ENEMY);

    GameEngine engine;
    engine.startNewRun(42);
    auto monster = createMonster(MonsterId::JAW_WORM, 0);
    engine.startCombat(monster);
    engine.combatState->enableLogging = false;
    BasicRules::registerRules(engine);

    CombatFlow flow;
    runToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    engine.combatState->hand.push_back(bashCopy);
    REQUIRE(PlayerActions::playCard(engine, flow, bashCopy, monster) == true);
    REQUIRE(monster->getPower(PowerId::VULNERABLE) != nullptr);
    REQUIRE(monster->getPower(PowerId::VULNERABLE)->getAmount() == 3);

    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        engine.combatState->player, engine.combatState->player, createPower(PowerId::STRENGTH, 2)));
    engine.actionManager.executeUntilBlocked(engine, flow);
    REQUIRE(engine.combatState->player->getPowerCount() == 1);

    engine.combatState->cleanup(engine);
    REQUIRE(engine.combatState->player->getPowerCount() == 0);
}
