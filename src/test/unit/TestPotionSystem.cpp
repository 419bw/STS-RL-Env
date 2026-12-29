#include <catch_amalgamated.hpp>
#include <algorithm>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/PlayerActions.h"
#include "src/potion/AbstractPotion.h"
#include "src/potion/Potions.h"
#include "src/power/Powers.h"
#include "src/character/Character.h"
#include "src/action/CardPlayActions.h"
#include "src/action/CombatActions.h"
#include "src/card/Cards.h"
#include "src/test/TestHelpers.h"

TEST_CASE("UsePotion rejects invalid states without consuming potion", "[potion][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 30), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto potion = createPotion(PotionId::STRENGTH_POTION);

    SECTION("wrong phase") {
        engine.runState->potions.push_back(potion);
        engine.combatState->hand.push_back(createCard(CardId::STRIKE));
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::DISCARD_FROM_HAND, 1, 1));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }

    SECTION("not player turn") {
        engine.runState->potions.push_back(potion);
        PlayerActions::endTurn(engine, flow);
        flow.tick(engine);
        REQUIRE_FALSE(engine.combatState->isPlayerTurn);
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }

    SECTION("potion not in inventory") {
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
    }

    SECTION("enemy potion rejects self target") {
        potion->targetType = PotionTarget::ENEMY;
        engine.runState->potions.push_back(potion);
        REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == false);
        REQUIRE(engine.runState->potions.size() == 1);
    }
}

TEST_CASE("UsePotion StrengthPotion grants 2 strength and consumes potion", "[potion][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 30), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto potion = createPotion(PotionId::STRENGTH_POTION);
    engine.runState->potions.push_back(potion);

    REQUIRE(PlayerActions::usePotion(engine, flow, potion, engine.combatState->player) == true);
    REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH) != nullptr);
    REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH)->getAmount() == 2);
    REQUIRE(std::find(engine.runState->potions.begin(), engine.runState->potions.end(), potion)
            == engine.runState->potions.end());
}

TEST_CASE("UsePotion removes potion before ON_POTION_USED so mutating potions vector is safe", "[potion][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("TestMonster", 30), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto used = createPotion(PotionId::STRENGTH_POTION);
    engine.runState->potions.push_back(used);

    bool callbackRan = false;
    engine.eventBus.subscribe(EventType::ON_POTION_USED, [&](GameEngine& e, void*) {
        callbackRan = true;
        // 触发时当前药水应已移除，且追加新元素引发扩容不会影响后续流程
        REQUIRE(e.runState->potions.empty());
        for (int i = 0; i < 8; ++i) {
            e.runState->potions.push_back(createPotion(PotionId::BLOCK_POTION));
        }
        return false;
    });

    REQUIRE(PlayerActions::usePotion(engine, flow, used, engine.combatState->player) == true);
    REQUIRE(callbackRan);
    REQUIRE(engine.runState->potions.size() == 8);
    REQUIRE(std::find(engine.runState->potions.begin(), engine.runState->potions.end(), used)
            == engine.runState->potions.end());
}

TEST_CASE("UsePotion FirePotion deals blockable THORNS damage and DexterityPotion grants Agility", "[potion][unit]") {
    SECTION("FirePotion validates enemy target and damages through block") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto m = engine.combatState->monsters[0];
        auto fire = createPotion(PotionId::FIRE_POTION);
        engine.runState->potions.push_back(fire);

        REQUIRE_FALSE(PlayerActions::usePotion(engine, flow, fire, engine.combatState->player));
        REQUIRE(engine.runState->potions.size() == 1);

        engine.actionManager.addAction(std::make_unique<GainBlockAction>(m, 5));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(PlayerActions::usePotion(engine, flow, fire, m));
        REQUIRE(m->block == 0);
        REQUIRE(m->current_hp == 35);
        REQUIRE(engine.runState->potions.empty());
    }

    SECTION("DexterityPotion grants 2 Agility and consumes potion") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto dex = createPotion(PotionId::DEXTERITY_POTION);
        engine.runState->potions.push_back(dex);

        REQUIRE(PlayerActions::usePotion(engine, flow, dex, nullptr));
        REQUIRE(engine.combatState->player->getPower(PowerId::AGILITY) != nullptr);
        REQUIRE(engine.combatState->player->getPower(PowerId::AGILITY)->getAmount() == 2);
        REQUIRE(engine.runState->potions.empty());
    }
}
