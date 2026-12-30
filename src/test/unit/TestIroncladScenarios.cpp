#include <catch_amalgamated.hpp>
#include "src/action/CardPlayActions.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/action/PlayerActions.h"
#include "src/action/PowerActions.h"
#include "src/card/Cards.h"
#include "src/intent/FixedBrain.h"
#include "src/intent/Intent.h"
#include "src/power/Powers.h"
#include "src/relic/Relics.h"
#include "src/state/CombatState.h"
#include "src/system/DeckSystem.h"
#include "src/test/TestHelpers.h"

namespace {

std::shared_ptr<AbstractCard> makeUpgraded(CardId id, int times = 1) {
    auto card = createCard(id);
    for (int i = 0; i < times; ++i) {
        card->upgrade();
    }
    return card;
}

class MultiHitAttackMonster final : public Monster {
    int hitDmg_;
    int hits_;
public:
    MultiHitAttackMonster(std::string name, int hp, int dmg, int hits)
        : Monster(std::move(name), hp), hitDmg_(dmg), hits_(hits) {
        setIntent(Intent::attack(dmg, hits, {}));
    }

    void takeTurn(GameEngine& engine) override {
        for (int i = 0; i < hits_; ++i) {
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                shared_from_this(), engine.combatState->player, hitDmg_, DamageType::ATTACK));
        }
    }
};

}  // namespace

TEST_CASE("DoubleTap replays Whirlwind with ChemicalX without doubling bonus and locks dead targets", "[scenario][ironclad][double_tap][unit]") {
    SECTION("3 energy Whirlwind with ChemicalX, DoubleTap, Rage, and SharpHide hits 5 + 5") {
        auto m = std::make_shared<Monster>("Guardian", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;

        p->addRelic(createRelic(RelicId::CHEMICAL_X), engine);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, m, createPower(PowerId::SHARP_HIDE, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        auto dt = createCard(CardId::DOUBLE_TAP);
        auto rage = createCard(CardId::RAGE);
        auto ww = createCard(CardId::WHIRLWIND);
        p->resetEnergy(4);
        combat.hand = {dt, rage, ww};

        REQUIRE(PlayerActions::playCard(engine, flow, dt, p));
        REQUIRE(PlayerActions::playCard(engine, flow, rage, p));
        REQUIRE(p->getEnergy() == 3);
        REQUIRE(PlayerActions::playCard(engine, flow, ww, nullptr));

        // 每次旋风斩均为 3 + 2 = 5 段（25 伤），总计 50 伤；
        // EventBus 暂按订阅顺序触发（未对齐原版“玩家能力先于怪物能力”的 80 HP / 2 甲）：
        // SharpHide 先于 Rage，故第 1 发掉血 2 后得 3 甲，第 2 发挡掉 2 后剩 1 甲再得 3 甲 = 4 甲（78 HP）
        REQUIRE(m->current_hp == 50);
        REQUIRE(p->current_hp == 78);
        REQUIRE(p->block == 4);
        REQUIRE(p->getPower(PowerId::DOUBLE_TAP) == nullptr);
        REQUIRE(combat.limbo.empty());
        REQUIRE(combat.discardPile.size() == 3);
    }

    SECTION("DoubleTap+ with 0 energy Whirlwind and ChemicalX hits 2 + 2 and spends only 1 charge") {
        auto m = std::make_shared<Monster>("Dummy", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;

        p->addRelic(createRelic(RelicId::CHEMICAL_X), engine);
        auto dtPlus = makeUpgraded(CardId::DOUBLE_TAP);
        auto ww = createCard(CardId::WHIRLWIND);
        p->resetEnergy(1);
        combat.hand = {dtPlus, ww};

        REQUIRE(PlayerActions::playCard(engine, flow, dtPlus, p));
        REQUIRE(p->getEnergy() == 0);
        REQUIRE(PlayerActions::playCard(engine, flow, ww, nullptr));

        REQUIRE(m->current_hp == 80);
        REQUIRE(p->getPower(PowerId::DOUBLE_TAP) != nullptr);
        REQUIRE(p->getPower(PowerId::DOUBLE_TAP)->getAmount() == 1);
        REQUIRE(combat.limbo.empty());

        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_TURN_START);
        REQUIRE(p->getPower(PowerId::DOUBLE_TAP) == nullptr);
    }

    SECTION("DoubleTap locks the original target even when hit 1 kills it") {
        auto m1 = std::make_shared<Monster>("Fragile", 3);
        auto m2 = std::make_shared<Monster>("Bystander", 50);
        auto fx = TestHelpers::makeReadyCombat({m1, m2});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;

        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, m1, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, m2, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        auto dt = createCard(CardId::DOUBLE_TAP);
        auto dk = createCard(CardId::DROPKICK);
        p->resetEnergy(2);
        combat.hand = {dt, dk};

        REQUIRE(PlayerActions::playCard(engine, flow, dt, p));
        REQUIRE(PlayerActions::playCard(engine, flow, dk, m1));

        REQUIRE(m1->isDead());
        REQUIRE(m2->current_hp == 50);
        REQUIRE(p->getPower(PowerId::DOUBLE_TAP) == nullptr);
        REQUIRE(combat.limbo.empty());
    }
}

TEST_CASE("Corruption exhaust engine integrates FeelNoPain, DarkEmbrace, Juggernaut, CharonsAshes, Barricade, and Havoc", "[scenario][ironclad][corruption][unit]") {
    auto m = std::make_shared<Monster>("Target", 100);
    auto fx = TestHelpers::makeReadyCombat(m);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto& combat = *engine.combatState;
    auto p = combat.player;

    p->addRelic(createRelic(RelicId::CHARONS_ASHES), engine);
    p->addRelic(createRelic(RelicId::CALIPERS), engine);
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        m, p, createPower(PowerId::FRAIL, 2)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    auto corr1 = createCard(CardId::CORRUPTION);
    auto corr2 = createCard(CardId::CORRUPTION);
    auto fnp = createCard(CardId::FEEL_NO_PAIN);
    auto de = createCard(CardId::DARK_EMBRACE);
    auto jugg = createCard(CardId::JUGGERNAUT);
    auto barr = createCard(CardId::BARRICADE);
    auto defend = createCard(CardId::DEFEND);
    auto entrench = createCard(CardId::ENTRENCH);
    auto ghostly = createCard(CardId::GHOSTLY_ARMOR);
    combat.hand = {corr1, corr2, fnp, de, jugg, barr, defend, entrench, ghostly};
    combat.drawPile = {
        createCard(CardId::INFLAME),
        createCard(CardId::SHRUG_IT_OFF),
        createCard(CardId::STRIKE),
        createCard(CardId::STRIKE),
    };
    p->resetEnergy(20);

    REQUIRE(PlayerActions::playCard(engine, flow, corr1, p));
    REQUIRE(PlayerActions::playCard(engine, flow, corr2, p));
    REQUIRE(p->getPower(PowerId::CORRUPTION)->getAmount() == 1);
    REQUIRE(PlayerActions::playCard(engine, flow, fnp, p));
    REQUIRE(PlayerActions::playCard(engine, flow, de, p));
    REQUIRE(PlayerActions::playCard(engine, flow, jugg, p));
    REQUIRE(PlayerActions::playCard(engine, flow, barr, p));

    int energyBeforeSkills = p->getEnergy();
    // Defend 在腐化下 0 费：Frail 使卡牌格挡 5->3，FeelNoPain 裸甲 3（不吃 Frail），触发 2 次 Juggernaut(10) + 1 次 CharonsAshes(3)
    REQUIRE(PlayerActions::playCard(engine, flow, defend, p));
    REQUIRE(p->getEnergy() == energyBeforeSkills);
    REQUIRE(p->block == 6);
    REQUIRE(m->current_hp == 87);
    REQUIRE_FALSE(defend->isExhaust);
    REQUIRE(combat.exhaustPile.size() == 1);
    REQUIRE(combat.exhaustPile[0] == defend);

    // Entrench 在腐化下 0 费：翻倍格挡 6->12，再触发 FNP(3) -> 15，Juggernaut 2 次(10) + CharonsAshes(3)
    REQUIRE(PlayerActions::playCard(engine, flow, entrench, p));
    REQUIRE(p->getEnergy() == energyBeforeSkills);
    REQUIRE(p->block == 15);
    REQUIRE(m->current_hp == 74);

    // Havoc 翻出牌堆顶 ShrugItOff（技能）走腐化必消耗；再翻出 Inflame（能力）仍正常生效消失不进消耗堆
    auto havoc1 = createCard(CardId::HAVOC);
    combat.hand.push_back(havoc1);
    // drawPile 顶是 STRIKE，先塞回目标顺序：[..., INFLAME, SHRUG_IT_OFF]
    combat.drawPile = {createCard(CardId::STRIKE), createCard(CardId::INFLAME), createCard(CardId::SHRUG_IT_OFF)};
    int exhaustBeforeHavoc = static_cast<int>(combat.exhaustPile.size());
    REQUIRE(PlayerActions::playCard(engine, flow, havoc1, p));
    REQUIRE(static_cast<int>(combat.exhaustPile.size()) == exhaustBeforeHavoc + 2);  // ShrugItOff + Havoc

    auto havoc2 = createCard(CardId::HAVOC);
    combat.hand.push_back(havoc2);
    combat.drawPile = {createCard(CardId::INFLAME)};
    REQUIRE(PlayerActions::playCard(engine, flow, havoc2, p));
    REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);
    REQUIRE(static_cast<int>(combat.exhaustPile.size()) == exhaustBeforeHavoc + 3);  // 仅 Havoc 消耗，Inflame 消失

    // 回合末留 GhostlyArmor 在手：虚无自动消耗并触发 FNP(3) + CharonsAshes(3) + Juggernaut(5)；下回合 Barricade 保留全部格挡（覆盖 Calipers）
    int blockEndTurn = p->block;
    int hpEndTurn = m->current_hp;
    PlayerActions::endTurn(engine, flow);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(p->block == blockEndTurn + 3);
    REQUIRE(m->current_hp == hpEndTurn - 8);
}

TEST_CASE("Rupture and BloodForBlood distinguish self-damage from external damage and respect TungstenRod", "[scenario][ironclad][rupture][unit]") {
    auto m = std::make_shared<Monster>("Enemy", 100);
    auto fx = TestHelpers::makeReadyCombat(m);
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto& combat = *engine.combatState;
    auto p = combat.player;

    p->addRelic(createRelic(RelicId::SELF_FORMING_CLAY), engine);
    p->addRelic(createRelic(RelicId::RUNIC_CUBE), engine);
    combat.drawPile = {
        createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE),
        createCard(CardId::STRIKE), createCard(CardId::STRIKE), createCard(CardId::STRIKE),
        createCard(CardId::STRIKE), createCard(CardId::STRIKE),
    };

    auto rupture = createCard(CardId::RUPTURE);
    auto bfb = createCard(CardId::BLOOD_FOR_BLOOD);
    auto offering = createCard(CardId::OFFERING);
    auto bloodletting = createCard(CardId::BLOODLETTING);
    auto hemo = createCard(CardId::HEMOKINESIS);
    auto combust1 = createCard(CardId::COMBUST);
    auto combust2 = createCard(CardId::COMBUST);
    auto brutality = createCard(CardId::BRUTALITY);
    auto regret = createCard(CardId::REGRET);
    p->resetEnergy(20);
    combat.hand = {rupture, bfb, offering, bloodletting, hemo, combust1, combust2, brutality, regret};

    REQUIRE(PlayerActions::playCard(engine, flow, rupture, p));
    REQUIRE(bfb->resolveBaseCost(combat) == 4);

    // 外来攻击与中毒（source == nullptr）不应触发 Rupture，但会推进 BloodForBlood 减费计数
    engine.actionManager.addAction(std::make_unique<DamageAction>(m, p, 3, DamageType::ATTACK));
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        m, p, createPower(PowerId::POISON, 2)));
    engine.actionManager.executeUntilBlocked(engine, flow);
    REQUIRE(p->getPower(PowerId::STRENGTH) == nullptr);
    REQUIRE(combat.playerHpLossCount == 1);
    REQUIRE(bfb->resolveBaseCost(combat) == 3);

    // Offering(6) + Bloodletting(3) + Hemokinesis(2) 均为自残：Rupture +3，BloodForBlood 降到 0 费
    REQUIRE(PlayerActions::playCard(engine, flow, offering, p));
    REQUIRE(PlayerActions::playCard(engine, flow, bloodletting, p));
    REQUIRE(PlayerActions::playCard(engine, flow, hemo, m));
    REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 3);
    REQUIRE(bfb->resolveBaseCost(combat) == 0);

    // Combust 叠加两次（掉血 2、打 10）；Regret 回合末掉血也带 player source，触发 Rupture
    REQUIRE(PlayerActions::playCard(engine, flow, combust1, p));
    REQUIRE(PlayerActions::playCard(engine, flow, combust2, p));
    REQUIRE(PlayerActions::playCard(engine, flow, brutality, p));
    int hpBeforeTurnEnd = p->current_hp;
    int mHpBeforeTurnEnd = m->current_hp;

    // 回合末 Combust(+1 Str, -2 HP, 10 dmg) + Regret(+1 Str, -HP) -> 下回合初 Poison(-2 HP, 无 Str) + Brutality(+1 Str, -1 HP)
    PlayerActions::endTurn(engine, flow);
    TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(p->current_hp < hpBeforeTurnEnd);
    REQUIRE(m->current_hp == mHpBeforeTurnEnd - 10);
    REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 6);
    // 跨回合仍保持 0 费（不受 ResetTurnCostsAction 影响）
    REQUIRE(bfb->resolveBaseCost(combat) == 0);
    // SelfFormingClay 对本回合 6 次掉血各叠加 3 点下回合格挡（6 * 3 = 18）
    REQUIRE(p->block == 18);

    // TungstenRod 将 Brutality 的 1 伤压为 0：不增加 playerHpLossCount、不触发 Rupture
    auto rodFx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
    auto rp = rodFx.engine.combatState->player;
    rp->addRelic(createRelic(RelicId::TUNGSTEN_ROD), rodFx.engine);
    rodFx.engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        rp, rp, createPower(PowerId::RUPTURE, 1)));
    rodFx.engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        rp, rp, createPower(PowerId::BRUTALITY, 1)));
    rodFx.engine.actionManager.executeUntilBlocked(rodFx.engine, rodFx.flow);
    int hpRodBefore = rp->current_hp;
    PlayerActions::endTurn(rodFx.engine, rodFx.flow);
    TestHelpers::advanceCombatToPhase(rodFx.engine, rodFx.flow, BattlePhase::PLAYER_ACTION);
    REQUIRE(rp->current_hp == hpRodBefore);
    REQUIRE(rodFx.engine.combatState->playerHpLossCount == 0);
    REQUIRE(rp->getPower(PowerId::STRENGTH) == nullptr);

    // Armaments 局中升级 BloodForBlood（4->3），动态费用同步再降 1
    auto upgM = std::make_shared<Monster>("Dummy", 50);
    auto upgFx = TestHelpers::makeReadyCombat(upgM);
    auto bfb2 = createCard(CardId::BLOOD_FOR_BLOOD);
    upgFx.engine.actionManager.addAction(std::make_unique<DamageAction>(
        upgM, upgFx.engine.combatState->player, 1, DamageType::ATTACK));
    upgFx.engine.actionManager.executeUntilBlocked(upgFx.engine, upgFx.flow);
    REQUIRE(bfb2->resolveBaseCost(*upgFx.engine.combatState) == 3);
    bfb2->upgrade();
    REQUIRE(bfb2->resolveBaseCost(*upgFx.engine.combatState) == 2);
}

TEST_CASE("Reaper caps overkill healing and ignores Thorns; Feed checks lethal, escape, and MarkOfTheBloom", "[scenario][ironclad][reaper][feed][unit]") {
    SECTION("Reaper heals exact clamped HP loss across blocked, living, and overkilled thorny targets") {
        auto m1 = std::make_shared<Monster>("ThornyLow", 2);
        auto m2 = std::make_shared<Monster>("Normal", 10);
        auto m3 = std::make_shared<Monster>("Armored", 50);
        auto fx = TestHelpers::makeReadyCombat({m1, m2, m3});
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;

        p->current_hp = 40;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            p, p, createPower(PowerId::STRENGTH, 2)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m1, m1, createPower(PowerId::THORNS, 3)));
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(m3, 6));
        engine.actionManager.executeUntilBlocked(engine, flow);

        auto reaper = createCard(CardId::REAPER);
        combat.hand = {reaper};
        REQUIRE(PlayerActions::playCard(engine, flow, reaper, nullptr));

        // 伤害 6：m1 掉 2（封顶并反伤 3 -> 37），m2 掉 6（剩 4），m3 全挡（掉 0）；总回血 2+6+0 = 8 -> 45
        REQUIRE(m1->isDead());
        REQUIRE(m2->current_hp == 4);
        REQUIRE(m3->current_hp == 50);
        REQUIRE(m3->block == 0);
        REQUIRE(p->current_hp == 45);
        REQUIRE(combat.exhaustPile.size() == 1);
        REQUIRE(combat.exhaustPile[0]->cardId == CardId::REAPER);
    }

    SECTION("Feed grants max HP only on non-escaped lethal kills and obeys MarkOfTheBloom") {
        auto mNonLethal = std::make_shared<Monster>("Tough", 50);
        auto fx1 = TestHelpers::makeReadyCombat(mNonLethal);
        int baseMax = fx1.engine.combatState->player->max_hp;
        auto f1 = createCard(CardId::FEED);
        fx1.engine.combatState->hand = {f1};
        REQUIRE(PlayerActions::playCard(fx1.engine, fx1.flow, f1, mNonLethal));
        REQUIRE(fx1.engine.combatState->player->max_hp == baseMax);

        auto mEscaped = std::make_shared<Monster>("Runner", 20);
        auto fx2 = TestHelpers::makeReadyCombat(mEscaped);
        fx2.engine.eventBus.subscribe(EventType::ON_HP_LOST,
            [mEscaped](GameEngine&, void* context) -> bool {
                auto* ctx = static_cast<DamageContext*>(context);
                if (ctx->target == mEscaped.get()) {
                    mEscaped->isEscaped = true;
                }
                return false;
            });
        auto f2 = createCard(CardId::FEED);
        fx2.engine.combatState->hand = {f2};
        // Feed 发起时目标仍存活，伤害结算后逃跑（current_hp > 0）：不应涨最大生命
        REQUIRE(PlayerActions::playCard(fx2.engine, fx2.flow, f2, mEscaped));
        REQUIRE(mEscaped->isEscaped);
        REQUIRE(mEscaped->current_hp == 10);
        REQUIRE(fx2.engine.combatState->player->max_hp == baseMax);

        auto mKill = std::make_shared<Monster>("Snack", 5);
        auto fx3 = TestHelpers::makeReadyCombat(mKill);
        auto p3 = fx3.engine.combatState->player;
        p3->current_hp = 50;
        auto f3 = createCard(CardId::FEED);
        fx3.engine.combatState->hand = {f3};
        REQUIRE(PlayerActions::playCard(fx3.engine, fx3.flow, f3, mKill));
        REQUIRE(p3->max_hp == baseMax + 3);
        REQUIRE(p3->current_hp == 53);

        auto mBloom = std::make_shared<Monster>("Snack2", 5);
        auto fx4 = TestHelpers::makeReadyCombat(mBloom);
        auto p4 = fx4.engine.combatState->player;
        p4->addRelic(createRelic(RelicId::MARK_OF_THE_BLOOM), fx4.engine);
        p4->current_hp = 50;
        auto f4 = createCard(CardId::FEED);
        fx4.engine.combatState->hand = {f4};
        REQUIRE(PlayerActions::playCard(fx4.engine, fx4.flow, f4, mBloom));
        REQUIRE(p4->max_hp == baseMax + 3);
        REQUIRE(p4->current_hp == 50);
    }
}

TEST_CASE("SpotWeakness, Rampage, DualWield, Exhume, SearingBlow, InfernalBlade, and ResetTurnCosts", "[scenario][ironclad][c3_misc][unit]") {
    SECTION("SpotWeakness grants Strength only for attack intents") {
        struct Case { IntentType type; bool expectsStr; };
        const Case cases[] = {
            {IntentType::ATTACK, true},
            {IntentType::ATTACK_DEFEND, true},
            {IntentType::ATTACK_DEBUFF, true},
            {IntentType::DEFEND, false},
            {IntentType::BUFF, false},
            {IntentType::DEBUFF, false},
            {IntentType::STUN, false},
        };
        for (const auto& tc : cases) {
            auto m = std::make_shared<Monster>("M", 50);
            m->setIntent(Intent(tc.type, tc.expectsStr ? 5 : 0, 1, 0, {}));
            auto fx = TestHelpers::makeReadyCombat(m);
            auto sw = makeUpgraded(CardId::SPOT_WEAKNESS);
            fx.engine.combatState->hand = {sw};
            REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, sw, m));
            auto str = fx.engine.combatState->player->getPower(PowerId::STRENGTH);
            REQUIRE((str != nullptr) == tc.expectsStr);
            if (tc.expectsStr) {
                REQUIRE(str->getAmount() == 4);
            }
        }
    }

    SECTION("Rampage growth survives DualWield cloning; Exhume excludes self; DualWield filters non-Attack/Power and overflows at 10") {
        auto m = std::make_shared<Monster>("Target", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;
        p->resetEnergy(10);

        auto rampage = createCard(CardId::RAMPAGE);
        combat.hand = {rampage};
        REQUIRE(PlayerActions::playCard(engine, flow, rampage, m));
        REQUIRE(m->current_hp == 92);

        // 把 Rampage 移回手牌并混入 Defend/Wound，DualWield+ 只允许选 Rampage 并复制 2 份
        combat.discardPile.clear();
        auto dwPlus = makeUpgraded(CardId::DUAL_WIELD);
        auto defend = createCard(CardId::DEFEND);
        auto wound = createCard(CardId::WOUND);
        combat.hand = {dwPlus, rampage, defend, wound};
        REQUIRE(PlayerActions::playCard(engine, flow, dwPlus, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(combat.selectionCtx->choices.size() == 1);
        REQUIRE(combat.selectionCtx->choices[0] == rampage);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(combat.currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(combat.hand.size() == 5);

        // 找到复制出的两张 Rampage，首张打出应保留 +5 成长（伤害 13）
        std::shared_ptr<AbstractCard> clonedRampage;
        for (const auto& c : combat.hand) {
            if (c->cardId == CardId::RAMPAGE && c != rampage) {
                clonedRampage = c;
                break;
            }
        }
        REQUIRE(clonedRampage != nullptr);
        REQUIRE(PlayerActions::playCard(engine, flow, clonedRampage, m));
        REQUIRE(m->current_hp == 79);

        // Exhume 不可发掘自身
        auto oldExhume = createCard(CardId::EXHUME);
        auto exhaustedStrike = createCard(CardId::STRIKE);
        combat.exhaustPile = {oldExhume, exhaustedStrike};
        auto exhume = createCard(CardId::EXHUME);
        combat.hand.push_back(exhume);
        REQUIRE(PlayerActions::playCard(engine, flow, exhume, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(combat.selectionCtx->choices.size() == 1);
        REQUIRE(combat.selectionCtx->choices[0] == exhaustedStrike);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(combat.currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(std::find(combat.hand.begin(), combat.hand.end(), exhaustedStrike) != combat.hand.end());

        // 手牌达上限时 DualWield+ 多余复制品溢出进弃牌堆
        combat.discardPile.clear();
        auto dwOverflow = makeUpgraded(CardId::DUAL_WIELD);
        auto keepStrike = createCard(CardId::STRIKE);
        combat.hand = {dwOverflow, keepStrike};
        for (int i = 0; i < 8; ++i) {
            combat.hand.push_back(createCard(CardId::WOUND));
        }
        REQUIRE(combat.hand.size() == 10);
        REQUIRE(PlayerActions::playCard(engine, flow, dwOverflow, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        PlayerActions::chooseCard(engine, flow, 0);
        REQUIRE(combat.hand.size() == 10);
        REQUIRE(combat.discardPile.size() == 2);
        REQUIRE(combat.discardPile[0]->cardId == CardId::STRIKE);
    }

    SECTION("SearingBlow upgrades repeatedly with exact damage formula and Armaments filters via canUpgrade") {
        const int expected[] = {12, 16, 21, 27};
        for (int n = 0; n < 4; ++n) {
            auto m = std::make_shared<Monster>("Target", 100);
            auto fx = TestHelpers::makeReadyCombat(m);
            auto sb = makeUpgraded(CardId::SEARING_BLOW, n);
            REQUIRE(sb->canUpgrade());
            fx.engine.combatState->hand = {sb};
            REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, sb, m));
            REQUIRE(m->current_hp == 100 - expected[n]);
        }

        auto m = std::make_shared<Monster>("Target", 100);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto arm = createCard(CardId::ARMAMENTS);
        auto sb1 = makeUpgraded(CardId::SEARING_BLOW, 1);
        auto strikePlus = makeUpgraded(CardId::STRIKE);
        auto wound = createCard(CardId::WOUND);
        auto injury = createCard(CardId::INJURY);
        fx.engine.combatState->hand = {arm, sb1, strikePlus, wound, injury};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, arm, fx.engine.combatState->player));
        REQUIRE(fx.engine.combatState->currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(fx.engine.combatState->selectionCtx->choices.size() == 1);
        REQUIRE(fx.engine.combatState->selectionCtx->choices[0] == sb1);
        PlayerActions::chooseCard(fx.engine, fx.flow, 0);
        REQUIRE(sb1->upgradeCount == 2);
    }

    SECTION("InfernalBlade excludes BASIC/SPECIAL/HEALING and ResetTurnCosts clears all piles only at turn end") {
        for (unsigned int seed = 1; seed <= 30; ++seed) {
            auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50), seed);
            auto ib = createCard(CardId::INFERNAL_BLADE);
            fx.engine.combatState->hand = {ib};
            REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, ib, nullptr));
            REQUIRE(fx.engine.combatState->hand.size() == 1);
            auto gen = fx.engine.combatState->hand[0];
            REQUIRE(gen->color == CardColor::RED);
            REQUIRE(gen->type == CardType::ATTACK);
            REQUIRE(gen->rarity != CardRarity::BASIC);
            REQUIRE(gen->rarity != CardRarity::SPECIAL);
            REQUIRE((gen->def().base.flags & CARD_FLAG_HEALING) == 0);
            REQUIRE(gen->getEffectiveCost() == (gen->cost == -1 ? -1 : 0));
        }

        // 同回合移入弃牌堆并捞回仍保持 0 费；回合末统一重置所有牌堆
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 50));
        auto& combat = *fx.engine.combatState;
        auto drawCard = createCard(CardId::BLUDGEON);
        auto discardCard = createCard(CardId::BLUDGEON);
        auto exhaustCard = createCard(CardId::BLUDGEON);
        auto retainedCard = createCard(CardId::BLUDGEON);
        drawCard->costForTurn = 0;
        discardCard->costForTurn = 0;
        exhaustCard->costForTurn = 0;
        retainedCard->costForTurn = 0;
        combat.drawPile = {drawCard};
        combat.discardPile = {discardCard};
        combat.exhaustPile = {exhaustCard};

        DeckSystem::moveToHand(fx.engine, discardCard);
        REQUIRE(discardCard->getEffectiveCost() == 0);

        PlayerActions::endTurn(fx.engine, fx.flow);
        TestHelpers::advanceCombatToPhase(fx.engine, fx.flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(drawCard->costForTurn == -99);
        REQUIRE(discardCard->costForTurn == -99);
        REQUIRE(exhaustCard->costForTurn == -99);
        REQUIRE(drawCard->getEffectiveCost() == 3);

        // 模拟符文金字塔保留在手牌中的牌：ResetTurnCostsAction 仍应清空 costForTurn
        combat.hand = {retainedCard};
        fx.engine.actionManager.addAction(std::make_unique<ResetTurnCostsAction>());
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(retainedCard->costForTurn == -99);
        REQUIRE(retainedCard->getEffectiveCost() == 3);
    }
}

TEST_CASE("Innate overflow opening draw, Anchor/Lantern/IceCream, Berserk, FlameBarrier, LimitBreak, Shockwave, Disarm, Pummel, and Brimstone", "[scenario][ironclad][c2][unit]") {
    SECTION("7 innate cards draw all 7 on Turn 1; 12 innate cards cap at 10; Anchor/Lantern/IceCream do not double recharge") {
        auto runCheck = [](int innateCount, int expectedHand) {
            GameEngine engine;
            CombatFlow flow;
            engine.startNewRun(99);
            engine.runState->enableLogging = false;
            engine.runState->masterDeck.clear();
            for (int i = 0; i < innateCount; ++i) {
                engine.runState->masterDeck.push_back(makeUpgraded(CardId::BRUTALITY));
            }
            for (int i = 0; i < 5; ++i) {
                engine.runState->masterDeck.push_back(createCard(CardId::STRIKE));
            }
            engine.runState->player->addRelic(createRelic(RelicId::ANCHOR), engine);
            engine.runState->player->addRelic(createRelic(RelicId::LANTERN), engine);
            engine.runState->player->addRelic(createRelic(RelicId::ICE_CREAM), engine);

            engine.startCombat(std::make_shared<Monster>("Dummy", 50));
            engine.combatState->enableLogging = false;
            BasicRules::registerRules(engine);
            TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION, 10);

            REQUIRE(static_cast<int>(engine.combatState->hand.size()) == expectedHand);
            for (const auto& c : engine.combatState->hand) {
                REQUIRE(c->isInnate);
            }
            REQUIRE(engine.combatState->player->block == 10);
            REQUIRE(engine.combatState->player->getEnergy() == 4);
        };
        runCheck(7, 7);
        runCheck(12, 10);
    }

    SECTION("FlameBarrier reflects multi-hit and expires on turn start; Berserk+/Brimstone/LimitBreak+/Shockwave/Disarm/Pummel interact cleanly") {
        auto m = std::make_shared<MultiHitAttackMonster>("Multi", 120, 4, 3);
        auto fx = TestHelpers::makeReadyCombat(m);
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto& combat = *engine.combatState;
        auto p = combat.player;

        p->addRelic(createRelic(RelicId::BRIMSTONE), engine);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, m, createPower(PowerId::ARTIFACT, 1)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            m, m, createPower(PowerId::SHARP_HIDE, 2)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        auto fb = createCard(CardId::FLAME_BARRIER);
        auto berserkPlus = makeUpgraded(CardId::BERSERK);
        auto shockwave = createCard(CardId::SHOCKWAVE);
        auto disarm = createCard(CardId::DISARM);
        auto lbPlus = makeUpgraded(CardId::LIMIT_BREAK);
        auto pummel = createCard(CardId::PUMMEL);
        p->resetEnergy(20);
        combat.hand = {fb, berserkPlus, shockwave, disarm, lbPlus, pummel};

        REQUIRE(PlayerActions::playCard(engine, flow, fb, p));
        REQUIRE(PlayerActions::playCard(engine, flow, berserkPlus, p));
        REQUIRE(p->getPower(PowerId::VULNERABLE)->getAmount() == 1);

        // Shockwave 先 Weak（被 Artifact 吞掉），再 Vulnerable（生效）
        REQUIRE(PlayerActions::playCard(engine, flow, shockwave, nullptr));
        REQUIRE(m->getPower(PowerId::ARTIFACT) == nullptr);
        REQUIRE(m->getPower(PowerId::WEAK) == nullptr);
        REQUIRE(m->getPower(PowerId::VULNERABLE)->getAmount() == 3);

        // Disarm 降 2 力量（无 Artifact 后生效为 -2）
        REQUIRE(PlayerActions::playCard(engine, flow, disarm, m));
        REQUIRE(m->getPower(PowerId::STRENGTH)->getAmount() == -2);

        // Pummel 打 4 段且消耗，SharpHide 仅按 1 张攻击牌触发 1 次（2 伤）
        int blockBeforePummel = p->block;
        REQUIRE(PlayerActions::playCard(engine, flow, pummel, m));
        REQUIRE(p->block == blockBeforePummel - 2);
        // Shockwave + Disarm + Pummel 均已消耗
        REQUIRE(combat.exhaustPile.size() == 3);
        REQUIRE(std::find(combat.exhaustPile.begin(), combat.exhaustPile.end(), pummel) != combat.exhaustPile.end());

        // 结束回合：Multi 打 3 段，每段受 FlameBarrier 反伤 4（总反伤 12）；下回合初 FlameBarrier 移除，Brimstone 给玩家 +2 力量/怪物 +1 力量，Berserk 给 +1 能量
        int mHpBeforeEnemyTurn = m->current_hp;
        PlayerActions::endTurn(engine, flow);
        TestHelpers::advanceCombatToPhase(engine, flow, BattlePhase::PLAYER_ACTION);
        REQUIRE(m->current_hp == mHpBeforeEnemyTurn - 12);
        REQUIRE(p->getPower(PowerId::FLAME_BARRIER) == nullptr);
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 2);
        REQUIRE(m->getPower(PowerId::STRENGTH)->getAmount() == -1);
        REQUIRE(p->getEnergy() == 4);

        // LimitBreak+ 翻倍力量（2 -> 4）且进弃牌堆不消耗
        combat.hand = {lbPlus};
        REQUIRE(PlayerActions::playCard(engine, flow, lbPlus, p));
        REQUIRE(p->getPower(PowerId::STRENGTH)->getAmount() == 4);
        REQUIRE(std::find(combat.discardPile.begin(), combat.discardPile.end(), lbPlus) != combat.discardPile.end());
        // Shockwave + Disarm + Pummel 均已消耗
        REQUIRE(combat.exhaustPile.size() == 3);
    }
}
