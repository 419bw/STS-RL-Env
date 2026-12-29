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
#include "src/action/RunActions.h"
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

TEST_CASE("Temp stat potions wear off at turn end unless blocked by Artifact", "[potion][unit]") {
    SECTION("SpeedPotion grants temporary Agility that expires at turn end") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto speed = createPotion(PotionId::SPEED_POTION);
        REQUIRE(RunActions::obtainPotion(engine, speed));

        REQUIRE(PlayerActions::usePotion(engine, flow, speed, nullptr));
        REQUIRE(engine.combatState->player->getPower(PowerId::AGILITY)->getAmount() == 5);
        REQUIRE(engine.combatState->player->getPower(PowerId::LOSE_AGILITY)->getAmount() == 5);

        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        auto agi = engine.combatState->player->getPower(PowerId::AGILITY);
        REQUIRE((agi == nullptr || agi->getAmount() == 0));
        REQUIRE(engine.combatState->player->getPower(PowerId::LOSE_AGILITY) == nullptr);
    }

    SECTION("AncientPotion blocks SteroidPotion's LoseStrength so Strength stays permanent") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto ancient = createPotion(PotionId::ANCIENT_POTION);
        auto steroid = createPotion(PotionId::STEROID_POTION);
        REQUIRE(RunActions::obtainPotion(engine, ancient));
        REQUIRE(RunActions::obtainPotion(engine, steroid));

        REQUIRE(PlayerActions::usePotion(engine, flow, ancient, nullptr));
        REQUIRE(PlayerActions::usePotion(engine, flow, steroid, nullptr));
        REQUIRE(engine.combatState->player->getPower(PowerId::ARTIFACT) == nullptr);
        REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH)->getAmount() == 5);
        REQUIRE(engine.combatState->player->getPower(PowerId::LOSE_STRENGTH) == nullptr);

        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        REQUIRE(engine.combatState->player->getPower(PowerId::STRENGTH)->getAmount() == 5);
    }
}

TEST_CASE("LiquidBronze Thorns only retaliates against ATTACK damage", "[potion][unit]") {
    auto monster = std::make_shared<Monster>("Attacker", 50);
    auto fx = TestHelpers::makeReadyCombat(monster, 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto bronze = createPotion(PotionId::LIQUID_BRONZE);
    REQUIRE(RunActions::obtainPotion(engine, bronze));
    REQUIRE(PlayerActions::usePotion(engine, flow, bronze, nullptr));

    SECTION("fully blocked ATTACK still triggers Thorns damage back") {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(player, 20));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 6, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(player->current_hp == player->max_hp);
        REQUIRE(monster->current_hp == 47);
    }

    SECTION("THORNS and HP_LOSS do not trigger retaliation") {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 5, DamageType::THORNS));
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 4));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(monster->current_hp == 50);
    }
}

TEST_CASE("EssenceOfSteel PlatedArmor grants block and only decays on unblocked enemy ATTACK", "[potion][unit]") {
    auto monster = std::make_shared<Monster>("Attacker", 50);
    auto fx = TestHelpers::makeReadyCombat(monster, 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    auto steel = createPotion(PotionId::ESSENCE_OF_STEEL);
    REQUIRE(RunActions::obtainPotion(engine, steel));
    REQUIRE(PlayerActions::usePotion(engine, flow, steel, nullptr));
    REQUIRE(player->getPower(PowerId::PLATED_ARMOR)->getAmount() == 4);

    SECTION("blocked ATTACK, THORNS, and self HP_LOSS preserve stacks") {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(player, 10));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 6, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 3, DamageType::THORNS));
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 2));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(player->getPower(PowerId::PLATED_ARMOR)->getAmount() == 4);
    }

    SECTION("unblocked enemy ATTACK decays PlatedArmor by 1") {
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            monster, player, 6, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(player->getPower(PowerId::PLATED_ARMOR)->getAmount() == 3);
    }
}

TEST_CASE("RegenPotion heals and decays each player turn end", "[potion][unit]") {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50), 1337);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto player = engine.combatState->player;
    engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 20));
    engine.actionManager.executeUntilBlocked(engine, flow);
    int hpBefore = player->current_hp;

    auto regen = createPotion(PotionId::REGEN_POTION);
    REQUIRE(RunActions::obtainPotion(engine, regen));
    REQUIRE(PlayerActions::usePotion(engine, flow, regen, nullptr));

    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
    REQUIRE(player->current_hp == hpBefore + 5);
    REQUIRE(player->getPower(PowerId::REGEN)->getAmount() == 4);

    // 推进到下一回合末，验证衰减后的治疗量为 4 并继续降到 3
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
    REQUIRE(player->current_hp == hpBefore + 9);
    REQUIRE(player->getPower(PowerId::REGEN)->getAmount() == 3);
}

TEST_CASE("ExplosivePotion, BloodPotion, FruitJuice, BlessingOfTheForge, and DistilledChaos scenarios", "[potion][unit]") {
    SECTION("ExplosivePotion damages all living monsters through block and skips dead ones") {
        auto m1 = std::make_shared<Monster>("M1", 30);
        auto m2 = std::make_shared<Monster>("M2", 30);
        auto m3 = std::make_shared<Monster>("M3", 30);
        auto fx = TestHelpers::makeReadyCombat({m1, m2, m3}, 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;

        engine.actionManager.addAction(std::make_unique<GainBlockAction>(m1, 4));
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(m3, 99));
        engine.actionManager.executeUntilBlocked(engine, flow);

        auto explosive = createPotion(PotionId::EXPLOSIVE_POTION);
        REQUIRE(RunActions::obtainPotion(engine, explosive));
        REQUIRE(PlayerActions::usePotion(engine, flow, explosive, nullptr));

        REQUIRE(m1->block == 0);
        REQUIRE(m1->current_hp == 24);
        REQUIRE(m2->current_hp == 20);
        REQUIRE(m3->isDead());
    }

    SECTION("BloodPotion heals 20% max HP capped at max and FruitJuice raises max HP via HealAmountQuery") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto player = engine.combatState->player;
        int initMax = player->max_hp;
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, 30));
        engine.actionManager.executeUntilBlocked(engine, flow);
        int hpAfterLoss = player->current_hp;

        auto blood = createPotion(PotionId::BLOOD_POTION);
        REQUIRE(RunActions::obtainPotion(engine, blood));
        REQUIRE(PlayerActions::usePotion(engine, flow, blood, nullptr));
        REQUIRE(player->current_hp == hpAfterLoss + static_cast<int>(initMax * 0.2f));

        auto juice = createPotion(PotionId::FRUIT_JUICE);
        REQUIRE(RunActions::obtainPotion(engine, juice));
        int hpBeforeJuice = player->current_hp;
        REQUIRE(PlayerActions::usePotion(engine, flow, juice, nullptr));
        REQUIRE(player->max_hp == initMax + 5);
        REQUIRE(player->current_hp == hpBeforeJuice + 5);
    }

    SECTION("BlessingOfTheForge upgrades non-status non-curse cards in hand") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50), 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& hand = engine.combatState->hand;
        hand.clear();

        auto strike = createCard(CardId::STRIKE);
        auto upgradedDefend = createCard(CardId::DEFEND);
        upgradedDefend->upgrade();
        auto wound = createCard(CardId::WOUND);
        auto injury = createCard(CardId::INJURY);
        hand = {strike, upgradedDefend, wound, injury};

        auto forge = createPotion(PotionId::BLESSING_OF_THE_FORGE);
        REQUIRE(RunActions::obtainPotion(engine, forge));
        REQUIRE(PlayerActions::usePotion(engine, flow, forge, nullptr));

        REQUIRE(strike->upgraded);
        REQUIRE(upgradedDefend->upgradeCount == 1);
        REQUIRE_FALSE(wound->upgraded);
        REQUIRE_FALSE(injury->upgraded);
    }

    SECTION("DistilledChaosPotion plays top 3 draw cards for free") {
        auto m = std::make_shared<Monster>("Dummy", 50);
        auto fx = TestHelpers::makeReadyCombat(m, 1337);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto player = engine.combatState->player;
        auto& draw = engine.combatState->drawPile;
        auto& discard = engine.combatState->discardPile;
        draw.clear();
        discard.clear();

        // drawPile.back() 为牌堆顶：依次打出 Strike(6 dmg), Defend(5 blk), Bash(8 dmg + 2 Vuln)
        draw.push_back(createCard(CardId::BASH));
        draw.push_back(createCard(CardId::DEFEND));
        draw.push_back(createCard(CardId::STRIKE));
        int energyBefore = player->getEnergy();

        auto chaos = createPotion(PotionId::DISTILLED_CHAOS_POTION);
        REQUIRE(RunActions::obtainPotion(engine, chaos));
        REQUIRE(PlayerActions::usePotion(engine, flow, chaos, nullptr));

        REQUIRE(player->getEnergy() == energyBefore);
        REQUIRE(player->block == 5);
        REQUIRE(m->current_hp == 50 - 6 - 8);
        REQUIRE(m->getPower(PowerId::VULNERABLE)->getAmount() == 2);
        REQUIRE(draw.empty());
        REQUIRE(discard.size() == 3);
    }
}
