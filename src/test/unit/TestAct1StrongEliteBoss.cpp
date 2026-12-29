#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/action/PlayerActions.h"
#include "src/character/Monsters.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/test/TestHelpers.h"

namespace {

TestHelpers::CombatFixture createAct1Engine(std::vector<std::shared_ptr<Monster>> monsters,
                                              uint64_t seed = 42,
                                              int initialGold = 100) {
    auto fx = TestHelpers::makeReadyCombat(std::move(monsters), static_cast<unsigned int>(seed));
    if (initialGold > 0) {
        RunActions::gainGold(fx.engine, initialGold);
    }
    fx.engine.actionManager.addAction(std::make_unique<GainEnergyAction>(fx.engine.combatState->player, 2));
    fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
    return fx;
}

class FixedThornsPower final : public AbstractPower {
public:
    explicit FixedThornsPower(int amount) : AbstractPower("TestThorns", amount, PowerType::BUFF) {}

    void onApply(GameEngine& engine) override {
        std::weak_ptr<AbstractPower> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_ATTACKED,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                auto owner = self->getOwner();
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target != owner.get() || ctx->info.type != DamageType::ATTACK || !ctx->info.source) {
                    return true;
                }
                eng.actionManager.addActionToFront(std::make_unique<DamageAction>(
                    owner, ctx->info.source->shared_from_this(), self->getAmount(), DamageType::THORNS));
                return true;
            });
    }
};

}  // namespace

TEST_CASE("Act 1 Strong Pool core monster contracts", "[monster][act1][strong][regression]") {
    SECTION("SlaverBlue Rake scales Weak by ascension") {
        const struct { int asc; int expectedWeak; } cases[] = {
            {0, 1},
            {17, 2},
        };
        for (const auto& tc : cases) {
            auto fx = createAct1Engine({createMonster(MonsterId::SLAVER_BLUE, tc.asc)});
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto slaver = engine.combatState->monsters[0];
            for (int i = 0; i < 30; ++i) {
                slaver->rollIntent(engine);
                if (slaver->getRealIntent().move_name == "Rake") break;
            }
            REQUIRE(slaver->getRealIntent().move_name == "Rake");
            engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(slaver));
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(engine.combatState->player->getPower(PowerId::WEAK)->getAmount() == tc.expectedWeak);
        }
    }

    SECTION("FungiBeast SporeCloud applies Vulnerable only while another monster lives") {
        auto soloFx = createAct1Engine({createMonster(MonsterId::FUNGI_BEAST, 0)});
        auto& solo = soloFx.engine;
        auto soloFungi = solo.combatState->monsters[0];
        solo.actionManager.addAction(std::make_unique<DamageAction>(
            solo.combatState->player, soloFungi, soloFungi->max_hp, DamageType::ATTACK));
        solo.actionManager.executeUntilBlocked(solo, soloFx.flow);
        REQUIRE(solo.combatState->player->getPower(PowerId::VULNERABLE) == nullptr);

        auto pairFx = createAct1Engine({
            createMonster(MonsterId::FUNGI_BEAST, 0),
            createMonster(MonsterId::GREMLIN_THIEF, 0),
        });
        auto& pair = pairFx.engine;
        auto fungi = pair.combatState->monsters[0];
        pair.actionManager.addAction(std::make_unique<DamageAction>(
            pair.combatState->player, fungi, fungi->max_hp, DamageType::ATTACK));
        pair.actionManager.executeUntilBlocked(pair, pairFx.flow);
        REQUIRE(pair.combatState->player->getPower(PowerId::VULNERABLE)->getAmount() == 2);
    }

    SECTION("GremlinWarrior Angry triggers on unblocked attack only") {
        auto fx = createAct1Engine({createMonster(MonsterId::GREMLIN_WARRIOR, 0)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto gw = engine.combatState->monsters[0];
        REQUIRE(gw->getPower(PowerId::ANGRY)->getAmount() == 1);

        engine.actionManager.addAction(std::make_unique<GainBlockAction>(gw, 10));
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, gw, 6, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(gw->getPower(PowerId::STRENGTH) == nullptr);

        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, gw, 6, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(gw->getPower(PowerId::STRENGTH)->getAmount() == 1);
    }

    SECTION("GremlinFat adds Frail at asc17 and GremlinTsundere protects ally then bashes alone") {
        auto fatFx = createAct1Engine({createMonster(MonsterId::GREMLIN_FAT, 17)});
        auto& fatEng = fatFx.engine;
        auto fat = fatEng.combatState->monsters[0];
        fatEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(fat));
        fatEng.actionManager.executeUntilBlocked(fatEng, fatFx.flow);
        REQUIRE(fatEng.combatState->player->getPower(PowerId::WEAK)->getAmount() == 1);
        REQUIRE(fatEng.combatState->player->getPower(PowerId::FRAIL)->getAmount() == 1);

        auto tsunFx = createAct1Engine({
            createMonster(MonsterId::GREMLIN_TSUNDERE, 0),
            createMonster(MonsterId::GREMLIN_THIEF, 0),
        });
        auto& tsunEng = tsunFx.engine;
        auto tsun = tsunEng.combatState->monsters[0];
        auto thief = tsunEng.combatState->monsters[1];
        REQUIRE(tsun->getRealIntent().move_name == "Protect");
        tsunEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(tsun));
        tsunEng.actionManager.executeUntilBlocked(tsunEng, tsunFx.flow);
        REQUIRE(thief->block > 0);
        REQUIRE(tsun->block == 0);

        tsunEng.actionManager.addAction(std::make_unique<LoseHpAction>(thief, 999));
        tsunEng.actionManager.executeUntilBlocked(tsunEng, tsunFx.flow);
        tsun->rollIntent(tsunEng);
        REQUIRE(tsun->getRealIntent().move_name == "Shield Bash");
    }

    SECTION("GremlinWizard charges twice then blasts and repeats per ascension") {
        const struct { int asc; const char* t4Move; } cases[] = {
            {0, "Charging"},
            {17, "Ultimate Blast"},
        };
        for (const auto& tc : cases) {
            auto fx = createAct1Engine({createMonster(MonsterId::GREMLIN_WIZARD, tc.asc)});
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto wiz = engine.combatState->monsters[0];
            const char* expected[] = {"Charging", "Charging", "Ultimate Blast", tc.t4Move};
            for (size_t i = 0; i < 4; ++i) {
                if (i > 0) {
                    wiz->rollIntent(engine);
                }
                REQUIRE(wiz->getRealIntent().move_name == expected[i]);
                engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(wiz));
                engine.actionManager.executeUntilBlocked(engine, flow);
            }
        }
    }

    SECTION("SlaverRed Entangle blocks only Attacks until turn end and does not stack") {
        auto fx = createAct1Engine({createMonster(MonsterId::SLAVER_RED, 0)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto slaver = engine.combatState->monsters[0];
        auto p = engine.combatState->player;
        REQUIRE(slaver->getRealIntent().move_name == "Stab");

        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            slaver, p, createPower(PowerId::ENTANGLE, -1)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            slaver, p, createPower(PowerId::ENTANGLE, -1)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(p->getPower(PowerId::ENTANGLE)->getAmount() == -1);

        auto strike = createCard(CardId::STRIKE);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {strike, defend};
        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, strike, slaver));
        REQUIRE(PlayerActions::playCard(engine, flow, defend, nullptr));

        engine.eventBus.publish(EventType::ON_TURN_END, engine, p.get());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(p->getPower(PowerId::ENTANGLE) == nullptr);
        REQUIRE(PlayerActions::playCard(engine, flow, strike, slaver));
    }

    SECTION("Large Slimes persist Split through reroll, avoid death event, and escape safely") {
        const struct { MonsterId parentId; MonsterId childId; } cases[] = {
            {MonsterId::ACID_SLIME_L, MonsterId::ACID_SLIME_M},
            {MonsterId::SPIKE_SLIME_L, MonsterId::SPIKE_SLIME_M},
        };
        for (const auto& tc : cases) {
            auto fx = createAct1Engine({createMonster(tc.parentId, 0)});
            auto& engine = fx.engine;
            auto& flow = fx.flow;
            auto parent = engine.combatState->monsters[0];
            int deaths = 0;
            engine.eventBus.subscribe(EventType::ON_MONSTER_DEATH, [&](GameEngine&, void*) {
                ++deaths;
                return true;
            });

            REQUIRE(parent->getPower(PowerId::SPLIT) != nullptr);

            int halfHp = parent->max_hp / 2;
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                engine.combatState->player, parent, parent->max_hp - halfHp, DamageType::ATTACK));
            engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(parent->getRealIntent().type == IntentType::UNKNOWN);
            REQUIRE(parent->getRealIntent().move_name == "Split");

            engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(parent));
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(deaths == 0);
            REQUIRE_FALSE(engine.combatState->isMonsterDead);
            REQUIRE(parent->isEscaped);
            REQUIRE(parent->isDead());
            REQUIRE(engine.combatState->monsters.size() == 2);

            int escapedHp = parent->current_hp;
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                engine.combatState->player, parent, 10, DamageType::ATTACK));
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(parent->current_hp == escapedHp);

            for (const auto& child : engine.combatState->monsters) {
                REQUIRE(child->monsterId == tc.childId);
                REQUIRE(child->max_hp == halfHp);
                REQUIRE(child->current_hp == halfHp);
                REQUIRE(child->getRealIntent().move_id == -1);
            }
        }
    }

    SECTION("Looter steals gold, refunds on kill, skips steal if Thorns kills, and ends battle on escape") {
        // Kill after steal refunds gold
        auto killFx = createAct1Engine({createMonster(MonsterId::LOOTER, 0)});
        auto& killEng = killFx.engine;
        auto kLooter = killEng.combatState->monsters[0];
        killEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(kLooter));
        killEng.actionManager.executeUntilBlocked(killEng, killFx.flow);
        REQUIRE(killEng.runState->gold == 85);
        killEng.actionManager.addAction(std::make_unique<DamageAction>(
            killEng.combatState->player, kLooter, kLooter->max_hp, DamageType::ATTACK));
        killEng.actionManager.executeUntilBlocked(killEng, killFx.flow);
        REQUIRE(killEng.runState->gold == 100);

        // Thorns lethal on Mug swing prevents stealing gold
        auto thornsFx = createAct1Engine({createMonster(MonsterId::LOOTER, 0)});
        auto& thornsEng = thornsFx.engine;
        auto tLooter = thornsEng.combatState->monsters[0];
        thornsEng.actionManager.addAction(std::make_unique<LoseHpAction>(tLooter, tLooter->current_hp - 5));
        thornsEng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            thornsEng.combatState->player, thornsEng.combatState->player, std::make_shared<FixedThornsPower>(10)));
        thornsEng.actionManager.executeUntilBlocked(thornsEng, thornsFx.flow);
        thornsEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(tLooter));
        thornsEng.actionManager.executeUntilBlocked(thornsEng, thornsFx.flow);
        REQUIRE(tLooter->isDead());
        REQUIRE(thornsEng.runState->gold == 100);

        // Escape naturally via real turn flow (Mug -> Mug -> [Lunge] -> Smoke Bomb -> Escape)
        auto escFx = createAct1Engine({createMonster(MonsterId::LOOTER, 0)});
        auto& escEng = escFx.engine;
        auto eLooter = escEng.combatState->monsters[0];
        int deaths = 0;
        escEng.eventBus.subscribe(EventType::ON_MONSTER_DEATH, [&](GameEngine&, void*) {
            ++deaths;
            return true;
        });

        int expectedGold = 100;
        bool sawSmokeBomb = false;
        for (int turn = 0; turn < 6 && !escEng.combatState->isMonsterDead; ++turn) {
            std::string move = eLooter->getRealIntent().move_name;
            if (move == "Mug" || move == "Lunge") {
                expectedGold -= 15;
            } else if (move == "Smoke Bomb") {
                sawSmokeBomb = true;
            }
            escEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(eLooter));
            escEng.actionManager.executeUntilBlocked(escEng, escFx.flow);
            if (move == "Smoke Bomb") {
                REQUIRE(eLooter->block == 6);
            }
            if (!escEng.combatState->isMonsterDead) {
                escEng.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
                escEng.actionManager.executeUntilBlocked(escEng, escFx.flow);
            }
        }
        REQUIRE(sawSmokeBomb);
        REQUIRE(deaths == 0);
        REQUIRE(eLooter->isEscaped);
        REQUIRE(escEng.combatState->isMonsterDead);
        REQUIRE(escEng.runState->gold == expectedGold);
    }

    SECTION("PHASE_MONSTER_TURN finishes monster 1 actions before monster 2 takeTurn begins") {
        class TurnStartHpSpy final : public Monster {
        public:
            int observedPlayerHp = -1;
            TurnStartHpSpy() : Monster("Spy", 50) {}
            void takeTurn(GameEngine& engine) override {
                observedPlayerHp = engine.combatState->player->current_hp;
            }
        };

        auto attacker = createMonster(MonsterId::GREMLIN_THIEF, 0);
        auto spy = std::make_shared<TurnStartHpSpy>();
        auto fx = createAct1Engine({attacker, spy});
        auto& engine = fx.engine;
        auto p = engine.combatState->player;
        int initHp = p->current_hp;

        int expectedDmg = attacker->getRealIntent().base_damage;
        engine.eventBus.publish(EventType::PHASE_MONSTER_TURN, engine);
        engine.actionManager.executeUntilBlocked(engine, fx.flow);

        REQUIRE(spy->observedPlayerHp == initHp - expectedDmg);
    }
}

TEST_CASE("Act 1 Elites follow vanilla move cycles and power contracts", "[monster][act1][elite][regression]") {
    SECTION("GremlinNob Enrage counts Skill cards including Havoc and follows asc18 pattern") {
        auto fx = createAct1Engine({createMonster(MonsterId::GREMLIN_NOB, 18)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto nob = engine.combatState->monsters[0];
        REQUIRE(nob->getRealIntent().move_name == "Bellow");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(nob));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(nob->getPower(PowerId::ENRAGE)->getAmount() == 3);

        auto havoc = createCard(CardId::HAVOC);
        engine.combatState->hand = {havoc};
        engine.combatState->drawPile = {createCard(CardId::STRIKE)};
        REQUIRE(PlayerActions::playCard(engine, flow, havoc, nullptr));
        REQUIRE(nob->getPower(PowerId::STRENGTH)->getAmount() == 3);

        auto havoc2 = createCard(CardId::HAVOC);
        engine.combatState->hand = {havoc2};
        engine.combatState->drawPile = {createCard(CardId::DEFEND)};
        REQUIRE(PlayerActions::playCard(engine, flow, havoc2, nullptr));
        REQUIRE(nob->getPower(PowerId::STRENGTH)->getAmount() == 9);

        const char* expected[] = {"Skull Bash", "Rush", "Rush", "Skull Bash"};
        for (const char* name : expected) {
            nob->rollIntent(engine);
            REQUIRE(nob->getRealIntent().move_name == name);
        }
    }

    SECTION("Sentry alternates Bolt/Beam by slot parity and Artifact blocks only debuffs") {
        auto fx = createAct1Engine({
            createMonster(MonsterId::SENTRY, 0),
            createMonster(MonsterId::SENTRY, 0),
        });
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto s0 = engine.combatState->monsters[0];
        auto s1 = engine.combatState->monsters[1];
        auto p = engine.combatState->player;
        REQUIRE(s0->getRealIntent().move_name == "Bolt");
        REQUIRE(s1->getRealIntent().move_name == "Beam");

        // Positive Strength passes Artifact without consuming it; negative Strength consumes Artifact
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, s0, createPower(PowerId::STRENGTH, 2)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, s0, createPower(PowerId::STRENGTH, -1)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(s0->getPower(PowerId::STRENGTH)->getAmount() == 2);
        REQUIRE(s0->getPower(PowerId::ARTIFACT) == nullptr);

        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, s1, createPower(PowerId::AGILITY, -1)));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(s1->getPower(PowerId::AGILITY) == nullptr);
        REQUIRE(s1->getPower(PowerId::ARTIFACT) == nullptr);

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(s0));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->discardPile.size() == 2);
        REQUIRE(engine.combatState->discardPile[0]->cardId == CardId::DAZED);
        REQUIRE(s0->getRealIntent().move_name == "Beam");
    }

    SECTION("Lagavulin wakes on HP loss into STUN, self-wakes in 3 turns, and stacks negative stats") {
        auto wakeFx = createAct1Engine({createMonster(MonsterId::LAGAVULIN, 0)});
        auto& wakeEng = wakeFx.engine;
        auto& flow = wakeFx.flow;
        auto laga = wakeEng.combatState->monsters[0];
        auto p = wakeEng.combatState->player;
        REQUIRE(laga->block == 8);
        REQUIRE(laga->getPower(PowerId::METALLICIZE)->getAmount() == 8);
        REQUIRE(laga->getRealIntent().move_name == "Sleep");

        wakeEng.actionManager.addAction(std::make_unique<DamageAction>(p, laga, 8, DamageType::ATTACK));
        wakeEng.actionManager.executeUntilBlocked(wakeEng, flow);
        REQUIRE(laga->getRealIntent().move_name == "Sleep");

        wakeEng.actionManager.addAction(std::make_unique<DamageAction>(p, laga, 1, DamageType::ATTACK));
        wakeEng.actionManager.executeUntilBlocked(wakeEng, flow);
        REQUIRE(laga->getRealIntent().type == IntentType::STUN);
        REQUIRE(laga->getPower(PowerId::METALLICIZE) == nullptr);

        const char* cycle[] = {"Attack", "Attack", "Siphon Soul"};
        for (const char* name : cycle) {
            wakeEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(laga));
            wakeEng.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
            wakeEng.actionManager.executeUntilBlocked(wakeEng, flow);
            REQUIRE(laga->getRealIntent().move_name == name);
        }

        wakeEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(laga));
        wakeEng.actionManager.executeUntilBlocked(wakeEng, flow);
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == -1);
        REQUIRE(p->getPower(PowerId::STRENGTH)->type == PowerType::DEBUFF);
        REQUIRE(p->getPower(PowerId::AGILITY)->getAmount() == -1);
        REQUIRE(p->getPower(PowerId::AGILITY)->type == PowerType::DEBUFF);

        // Verify -1 sentinel no longer swallows stacking (+2 flips back to BUFF, -1 stacks to -2)
        wakeEng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::STRENGTH, 2)));
        wakeEng.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::AGILITY, -1)));
        wakeEng.actionManager.executeUntilBlocked(wakeEng, flow);
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 1);
        REQUIRE(p->getPower(PowerId::STRENGTH)->type == PowerType::BUFF);
        REQUIRE(p->getPower(PowerId::AGILITY)->getAmount() == -2);
        REQUIRE(p->getPower(PowerId::AGILITY)->type == PowerType::DEBUFF);

        auto sleepFx = createAct1Engine({createMonster(MonsterId::LAGAVULIN, 0)});
        auto& sleepEng = sleepFx.engine;
        auto sLaga = sleepEng.combatState->monsters[0];
        for (int i = 0; i < 3; ++i) {
            sleepEng.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(sLaga));
            sleepEng.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
            sleepEng.actionManager.executeUntilBlocked(sleepEng, sleepFx.flow);
        }
        REQUIRE(sLaga->getPower(PowerId::METALLICIZE) == nullptr);
        REQUIRE(sLaga->getRealIntent().move_name == "Attack");
    }
}

TEST_CASE("Act 1 Bosses follow vanilla phases, splits, and card interactions", "[monster][act1][boss][regression]") {
    SECTION("SlimeBoss cycles Goop Spray -> Preparing -> Slam and splits recursively") {
        auto fx = createAct1Engine({createMonster(MonsterId::SLIME_BOSS, 0)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto boss = engine.combatState->monsters[0];
        REQUIRE(boss->getRealIntent().move_name == "Goop Spray");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(boss));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->discardPile.size() == 3);
        REQUIRE(boss->getRealIntent().move_name == "Preparing");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(boss));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(boss->getRealIntent().move_name == "Slam");

        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, boss, 70, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(boss->getRealIntent().move_name == "Split");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(boss));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->monsters.size() == 2);
        auto aL = engine.combatState->monsters[0];
        auto sL = engine.combatState->monsters[1];
        REQUIRE(aL->monsterId == MonsterId::ACID_SLIME_L);
        REQUIRE(sL->monsterId == MonsterId::SPIKE_SLIME_L);
        REQUIRE(aL->getPower(PowerId::SPLIT) != nullptr);
        REQUIRE(sL->getPower(PowerId::SPLIT) != nullptr);

        engine.actionManager.addAction(std::make_unique<DamageAction>(
            engine.combatState->player, aL, 35, DamageType::ATTACK));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(aL->getRealIntent().move_name == "Split");
    }

    SECTION("Hexaghost locks Divider on Activate, loops 7 steps, and upgrades only draw/discard Burns") {
        auto fx = createAct1Engine({createMonster(MonsterId::HEXAGHOST, 0)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto hg = engine.combatState->monsters[0];
        auto p = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(p, p->current_hp - 72));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(hg->getRealIntent().move_name == "Activate");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(hg));
        engine.actionManager.executeUntilBlocked(engine, flow);
        // Changing HP after Activate must not alter Divider
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(p, p->current_hp - 20));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(hg->getRealIntent().move_name == "Divider");
        REQUIRE(hg->getRealIntent().base_damage == 7);
        REQUIRE(hg->getRealIntent().hit_count == 6);

        const char* expected[] = {"Sear", "Tackle", "Sear", "Inflame", "Tackle", "Sear", "Inferno"};
        for (const char* name : expected) {
            engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(hg));
            engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(hg->getRealIntent().move_name == name);
        }

        auto drawBurn = createCard(CardId::BURN);
        auto handBurn = createCard(CardId::BURN);
        auto upgradedDiscardBurn = createCard(CardId::BURN);
        upgradedDiscardBurn->upgrade();
        engine.combatState->drawPile.push_back(drawBurn);
        engine.combatState->hand.push_back(handBurn);
        engine.combatState->discardPile.push_back(upgradedDiscardBurn);
        size_t discardBefore = engine.combatState->discardPile.size();

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(hg));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(drawBurn->upgraded);
        REQUIRE_FALSE(handBurn->upgraded);
        REQUIRE(upgradedDiscardBurn->upgradeCount == 1);
        REQUIRE(engine.combatState->discardPile.size() == discardBefore + 3);
        REQUIRE(hg->getRealIntent().move_name == "Sear");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(hg));
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(engine.combatState->discardPile.back()->upgraded);
    }

    SECTION("TheGuardian cycles forms, triggers ModeShift on multi-hit, and hits once per Attack card") {
        auto fx = createAct1Engine({createMonster(MonsterId::THE_GUARDIAN, 0)});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto g = engine.combatState->monsters[0];
        auto p = engine.combatState->player;
        REQUIRE(g->getRealIntent().move_name == "Charging Up");

        const char* cycle[] = {"Fierce Bash", "Vent Steam", "Whirlwind", "Charging Up"};
        for (const char* name : cycle) {
            engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(g));
            engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
            engine.actionManager.executeUntilBlocked(engine, flow);
            REQUIRE(g->getRealIntent().move_name == name);
        }

        REQUIRE(p->getPower(PowerId::WEAK)->getAmount() == 2);
        REQUIRE(p->getPower(PowerId::VULNERABLE)->getAmount() == 2);
        p->clearPowers(engine);

        engine.actionManager.addAction(std::make_unique<ClearBlockAction>(g));
        engine.actionManager.addAction(std::make_unique<DamageAction>(p, g, 15, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<DamageAction>(p, g, 15, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(g->getPower(PowerId::MODE_SHIFT) == nullptr);
        REQUIRE(g->block == 20);
        REQUIRE(g->getRealIntent().move_name == "Close Up");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(g));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(g->getPower(PowerId::SHARP_HIDE)->getAmount() == 3);
        REQUIRE(g->getRealIntent().move_name == "Roll Attack");

        int hpBefore = p->current_hp;
        auto twin = createCard(CardId::TWIN_STRIKE);
        auto defend = createCard(CardId::DEFEND);
        engine.combatState->hand = {twin, defend};
        REQUIRE(PlayerActions::playCard(engine, flow, twin, g));
        REQUIRE(p->current_hp == hpBefore - 3);
        REQUIRE(PlayerActions::playCard(engine, flow, defend, nullptr));
        REQUIRE(p->current_hp == hpBefore - 3);

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(g));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(g->getRealIntent().move_name == "Twin Slam");

        engine.actionManager.addAction(std::make_unique<MonsterTakeTurnAction>(g));
        engine.actionManager.addAction(std::make_unique<RollAllMonsterIntentsAction>());
        engine.actionManager.executeUntilBlocked(engine, flow);
        REQUIRE(g->getPower(PowerId::SHARP_HIDE) == nullptr);
        REQUIRE(g->getPower(PowerId::MODE_SHIFT)->getAmount() == 40);
        REQUIRE(g->getRealIntent().move_name == "Whirlwind");
    }
}
