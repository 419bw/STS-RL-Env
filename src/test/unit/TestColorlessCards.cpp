#include <catch_amalgamated.hpp>
#include <algorithm>
#include <set>
#include <vector>
#include "src/action/CombatActions.h"
#include "src/action/PlayerActions.h"
#include "src/action/TurnActions.h"
#include "src/card/Cards.h"
#include "src/event/EventBus.h"
#include "src/flow/CombatFlow.h"
#include "src/power/Powers.h"
#include "src/system/DeckSystem.h"
#include "src/system/RewardSystem.h"
#include "src/test/TestHelpers.h"

TEST_CASE("All 20 uncommon colorless cards exist and healing cards stay out of combat RNG", "[colorless]") {
    std::vector<CardId> pool = RewardSystem::collectRewardPool(CardColor::COLORLESS, CardRarity::UNCOMMON);
    REQUIRE(pool.size() == 20);
    for (CardId cid : pool) {
        auto card = createCard(cid);
        REQUIRE(card != nullptr);
        REQUIRE(card->color == CardColor::COLORLESS);
        REQUIRE(card->rarity == CardRarity::UNCOMMON);
    }

    RngEngine rng(800);
    for (int i = 0; i < 200; ++i) {
        CardId cid = RewardSystem::rollRandomCombatCard(rng, CardColor::COLORLESS);
        REQUIRE(cid != CardId::UNKNOWN);
        const CardDef& def = getCardDef(cid);
        REQUIRE((def.base.flags & CARD_FLAG_HEALING) == 0);
        REQUIRE(def.type != CardType::STATUS);
        REQUIRE(def.type != CardType::CURSE);
    }
}

TEST_CASE("Simple uncommon colorless cards enforce exact vanilla mechanics", "[colorless]") {
    SECTION("BandageUp heals 4/6, exhausts, and carries HEALING flag") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 801);
        auto& combat = *fx.engine.combatState;
        combat.player->max_hp = 80;
        combat.player->current_hp = 50;

        auto base = createCard(CardId::BANDAGE_UP);
        auto upg = createCard(CardId::BANDAGE_UP);
        upg->upgrade();
        REQUIRE((base->def().base.flags & CARD_FLAG_HEALING) != 0);
        combat.hand = {base, upg};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, base, combat.player));
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, upg, combat.player));
        REQUIRE(combat.player->current_hp == 60);
        REQUIRE(combat.exhaustPile.size() == 2);
    }

    SECTION("Blind and Trip target single enemy and switch to ALL_ENEMY when upgraded") {
        struct Case {
            CardId card;
            PowerId power;
        };
        for (const auto& tc : {Case{CardId::BLIND, PowerId::WEAK}, Case{CardId::TRIP, PowerId::VULNERABLE}}) {
            std::vector<std::shared_ptr<Monster>> enemies = {
                std::make_shared<Monster>("A", 40),
                std::make_shared<Monster>("B", 40),
            };
            auto fx = TestHelpers::makeReadyCombat(enemies, 802);
            auto& combat = *fx.engine.combatState;

            auto base = createCard(tc.card);
            auto upg = createCard(tc.card);
            upg->upgrade();
            REQUIRE(base->targetType == CardTarget::ENEMY);
            REQUIRE(upg->targetType == CardTarget::ALL_ENEMY);

            combat.hand = {base};
            REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, base, enemies[0]));
            REQUIRE(enemies[0]->getPower(tc.power)->getAmount() == 2);
            REQUIRE(enemies[1]->getPower(tc.power) == nullptr);

            combat.hand = {upg};
            REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, upg, nullptr));
            REQUIRE(enemies[0]->getPower(tc.power)->getAmount() == 4);
            REQUIRE(enemies[1]->getPower(tc.power)->getAmount() == 2);
        }
    }

    SECTION("DeepBreath skips shuffling when discard is empty and shuffles once when non-empty") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 803);
        auto& combat = *fx.engine.combatState;
        int shuffles = 0;
        fx.engine.eventBus.subscribe(EventType::ON_SHUFFLE, [&shuffles](GameEngine&, void*) {
            ++shuffles;
            return true;
        });

        auto s1 = createCard(CardId::STRIKE);
        auto d1 = createCard(CardId::DEFEND);
        auto b1 = createCard(CardId::BASH);
        auto db1 = createCard(CardId::DEEP_BREATH);
        combat.drawPile = {s1, d1, b1};
        combat.discardPile.clear();
        combat.hand = {db1};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, db1, combat.player));
        REQUIRE(shuffles == 0);
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.hand[0] == b1);
        REQUIRE(combat.drawPile[0] == s1);
        REQUIRE(combat.drawPile[1] == d1);

        auto db2 = createCard(CardId::DEEP_BREATH);
        db2->upgrade();
        combat.discardPile = {createCard(CardId::ANGER)};
        combat.hand = {db2};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, db2, combat.player));
        REQUIRE(shuffles == 1);
        REQUIRE(combat.discardPile.size() == 1);  // DeepBreath itself discarded after play
        REQUIRE(combat.hand.size() == 2);
    }

    SECTION("DramaticEntrance, Finesse, FlashOfSteel, GoodInstincts, Impatience, MindBlast, Panacea, SwiftStrike") {
        std::vector<std::shared_ptr<Monster>> enemies = {
            std::make_shared<Monster>("A", 50),
            std::make_shared<Monster>("B", 50),
        };
        auto fx = TestHelpers::makeReadyCombat(enemies, 804);
        auto& combat = *fx.engine.combatState;

        auto de = createCard(CardId::DRAMATIC_ENTRANCE);
        REQUIRE(de->isInnate);
        REQUIRE(de->isExhaust);
        combat.hand = {de};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, de, nullptr));
        REQUIRE(enemies[0]->current_hp == 42);
        REQUIRE(enemies[1]->current_hp == 42);
        REQUIRE(combat.exhaustPile.size() == 1);

        auto fin = createCard(CardId::FINESSE);
        auto gi = createCard(CardId::GOOD_INSTINCTS);
        auto fos = createCard(CardId::FLASH_OF_STEEL);
        auto ss = createCard(CardId::SWIFT_STRIKE);
        auto pan = createCard(CardId::PANACEA);
        REQUIRE(ss->isStrike);
        combat.drawPile = {createCard(CardId::DEFEND), createCard(CardId::DEFEND), createCard(CardId::DEFEND)};
        combat.hand = {fin, gi, fos, ss, pan};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, fin, combat.player));
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, gi, combat.player));
        REQUIRE(combat.player->block == 8);
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, fos, enemies[0]));
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, ss, enemies[0]));
        REQUIRE(enemies[0]->current_hp == 32);
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, pan, combat.player));
        REQUIRE(combat.player->getPower(PowerId::ARTIFACT)->getAmount() == 1);

        // MindBlast 造成 drawPile.size() 伤害
        combat.drawPile = {createCard(CardId::STRIKE), createCard(CardId::STRIKE),
                           createCard(CardId::STRIKE), createCard(CardId::STRIKE)};
        auto mb = createCard(CardId::MIND_BLAST);
        REQUIRE(mb->isInnate);
        REQUIRE(mb->cost == 2);
        mb->upgrade();
        REQUIRE(mb->cost == 1);
        combat.hand = {mb};
        combat.player->resetEnergy(1);
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, mb, enemies[1]));
        REQUIRE(enemies[1]->current_hp == 38);

        // Impatience：有攻击牌不抽，无攻击牌抽 2
        auto imp1 = createCard(CardId::IMPATIENCE);
        combat.hand = {imp1, createCard(CardId::STRIKE)};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, imp1, nullptr));
        REQUIRE(combat.hand.size() == 1);

        auto imp2 = createCard(CardId::IMPATIENCE);
        combat.hand = {imp2, createCard(CardId::DEFEND)};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, imp2, nullptr));
        REQUIRE(combat.hand.size() == 3);
    }
}

TEST_CASE("DarkShackles, PanicButton, JackOfAllTrades, and Madness edge cases", "[colorless]") {
    SECTION("DarkShackles avoids gifting permanent Strength when target has Artifact") {
        std::vector<std::shared_ptr<Monster>> enemies = {
            std::make_shared<Monster>("Plain", 50),
            std::make_shared<Monster>("Sentry", 50),
        };
        auto fx = TestHelpers::makeReadyCombat(enemies, 810);
        auto& combat = *fx.engine.combatState;
        enemies[1]->addPower(createPower(PowerId::ARTIFACT, 1));

        auto ds1 = createCard(CardId::DARK_SHACKLES);
        auto ds2 = createCard(CardId::DARK_SHACKLES);
        ds2->upgrade();
        combat.hand = {ds1, ds2};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, ds1, enemies[0]));
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, ds2, enemies[1]));

        // Plain 减力 9 并挂 9 层 GainStrength，回合末恢复为 0
        REQUIRE(enemies[0]->getPower(PowerId::STRENGTH)->getAmount() == -9);
        REQUIRE(enemies[0]->getPower(PowerId::GAIN_STRENGTH)->getAmount() == 9);
        fx.engine.eventBus.publish(EventType::ON_TURN_END, fx.engine, enemies[0].get());
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(enemies[0]->getPower(PowerId::STRENGTH) == nullptr);
        REQUIRE(enemies[0]->getPower(PowerId::GAIN_STRENGTH) == nullptr);

        // Sentry 仅消耗 1 层 Artifact，不挂 GainStrength，回合末不会白加永久力量
        REQUIRE(enemies[1]->getPower(PowerId::ARTIFACT) == nullptr);
        REQUIRE(enemies[1]->getPower(PowerId::STRENGTH) == nullptr);
        REQUIRE(enemies[1]->getPower(PowerId::GAIN_STRENGTH) == nullptr);
        fx.engine.eventBus.publish(EventType::ON_TURN_END, fx.engine, enemies[1].get());
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(enemies[1]->getPower(PowerId::STRENGTH) == nullptr);
    }

    SECTION("PanicButton blocks card block only and ticks down over two rounds") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 811);
        auto& combat = *fx.engine.combatState;
        auto pb = createCard(CardId::PANIC_BUTTON);
        auto def = createCard(CardId::DEFEND);
        combat.hand = {pb, def};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, pb, combat.player));
        REQUIRE(combat.player->block == 30);
        REQUIRE(combat.player->getPower(PowerId::NO_BLOCK)->getAmount() == 2);

        // 卡牌格挡被拦为 0，非卡牌裸格挡（遗物/药水/Power）照常生效
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, def, combat.player));
        REQUIRE(combat.player->block == 30);
        fx.engine.actionManager.addAction(std::make_unique<GainBlockAction>(combat.player, 6));
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(combat.player->block == 36);

        // 两轮后消散，第 3 回合恢复正常卡牌格挡
        fx.engine.eventBus.publish(EventType::ON_ROUND_END, fx.engine);
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(combat.player->getPower(PowerId::NO_BLOCK)->getAmount() == 1);
        fx.engine.eventBus.publish(EventType::ON_ROUND_END, fx.engine);
        fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
        REQUIRE(combat.player->getPower(PowerId::NO_BLOCK) == nullptr);

        auto def2 = createCard(CardId::DEFEND);
        combat.hand = {def2};
        combat.player->block = 0;
        combat.player->resetEnergy(3);
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, def2, combat.player));
        REQUIRE(combat.player->block == 5);
    }

    SECTION("JackOfAllTrades adds non-healing colorless cards and Madness ignores 0/X/unplayable") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 812);
        auto& combat = *fx.engine.combatState;
        auto joat = createCard(CardId::JACK_OF_ALL_TRADES);
        joat->upgrade();
        combat.hand = {joat};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, joat, nullptr));
        REQUIRE(combat.hand.size() == 2);
        for (const auto& c : combat.hand) {
            REQUIRE(c->color == CardColor::COLORLESS);
            REQUIRE((c->def().base.flags & CARD_FLAG_HEALING) == 0);
        }

        // Madness 仅从 >0 费牌里挑，且永久降至 0 费（跨回合保留）
        auto mad = createCard(CardId::MADNESS);
        mad->upgrade();
        auto zero = createCard(CardId::FINESSE);
        auto xCost = createCard(CardId::WHIRLWIND);
        auto curse = createCard(CardId::INJURY);
        auto bludg = createCard(CardId::BLUDGEON);
        combat.hand = {mad, zero, xCost, curse, bludg};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, mad, combat.player));
        REQUIRE(bludg->cost == 0);
        REQUIRE(bludg->getEffectiveCost() == 0);
        REQUIRE(xCost->cost == -1);
        REQUIRE(curse->cost == -2);

        DeckSystem::resetTurnCosts(fx.engine);
        REQUIRE(bludg->getEffectiveCost() == 0);
    }
}

TEST_CASE("Purity, Enlightenment, Forethought, and Discovery selection and cost rules", "[colorless]") {
    SECTION("Purity exhausts 0..3 cards from hand") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 820);
        auto& combat = *fx.engine.combatState;
        auto pur = createCard(CardId::PURITY);
        combat.hand = {pur, createCard(CardId::STRIKE), createCard(CardId::DEFEND), createCard(CardId::BASH)};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, pur, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(combat.selectionCtx->minSelection == 0);
        REQUIRE(combat.selectionCtx->maxSelection == 3);
        PlayerActions::chooseCards(fx.engine, fx.flow, {0, 2});
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.exhaustPile.size() == 3);  // Purity + 2 chosen
    }

    SECTION("Enlightenment reduces >1 cost cards for turn or for combat when upgraded") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 821);
        auto& combat = *fx.engine.combatState;
        auto eBase = createCard(CardId::ENLIGHTENMENT);
        auto b1 = createCard(CardId::BLUDGEON);
        auto x1 = createCard(CardId::WHIRLWIND);
        auto s1 = createCard(CardId::STRIKE);
        combat.hand = {eBase, b1, x1, s1};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, eBase, combat.player));
        REQUIRE(b1->getEffectiveCost() == 1);
        REQUIRE(b1->cost == 3);
        REQUIRE(x1->getEffectiveCost() == -1);
        REQUIRE(s1->getEffectiveCost() == 1);

        DeckSystem::resetTurnCosts(fx.engine);
        REQUIRE(b1->getEffectiveCost() == 3);

        auto eUpg = createCard(CardId::ENLIGHTENMENT);
        eUpg->upgrade();
        combat.hand = {eUpg, b1};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, eUpg, combat.player));
        DeckSystem::resetTurnCosts(fx.engine);
        REQUIRE(b1->cost == 1);
        REQUIRE(b1->getEffectiveCost() == 1);
    }

    SECTION("Forethought auto-picks single card and preserves freeToPlayOnce until played") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 822);
        auto& combat = *fx.engine.combatState;
        auto ft = createCard(CardId::FORETHOUGHT);
        auto bludg = createCard(CardId::BLUDGEON);
        combat.drawPile = {createCard(CardId::STRIKE)};
        combat.hand = {ft, bludg};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, ft, nullptr));
        REQUIRE(combat.currentPhase == StatePhase::PLAYING_CARD);
        REQUIRE(combat.drawPile.front() == bludg);
        REQUIRE(bludg->freeToPlayOnce);

        // freeToPlayOnce 跨回合保留，打出 0 费消耗后清零
        DeckSystem::resetTurnCosts(fx.engine);
        REQUIRE(bludg->freeToPlayOnce);
        combat.hand = {bludg};
        combat.player->resetEnergy(0);
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, bludg, combat.monsters[0]));
        REQUIRE(combat.monsters[0]->current_hp == 8);
        REQUIRE_FALSE(bludg->freeToPlayOnce);
    }

    SECTION("Discovery offers 3 distinct cards, drops exhaust on upgrade, and keeps X-cost cards at -1") {
        auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Dummy", 40), 823);
        auto& combat = *fx.engine.combatState;
        auto disc = createCard(CardId::DISCOVERY);
        auto discUpg = createCard(CardId::DISCOVERY);
        discUpg->upgrade();
        REQUIRE(disc->isExhaust);
        REQUIRE_FALSE(discUpg->isExhaust);

        combat.hand = {disc};
        REQUIRE(PlayerActions::playCard(fx.engine, fx.flow, disc, combat.player));
        REQUIRE(combat.currentPhase == StatePhase::WAITING_FOR_CARD_SELECTION);
        REQUIRE(combat.selectionCtx->choices.size() == 3);
        std::set<CardId> ids;
        for (const auto& c : combat.selectionCtx->choices) {
            REQUIRE(ids.insert(c->cardId).second);
        }
        auto chosen = combat.selectionCtx->choices[0];
        PlayerActions::chooseCard(fx.engine, fx.flow, 0);
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.hand[0] == chosen);
        REQUIRE(chosen->getEffectiveCost() == (chosen->cost == -1 ? -1 : 0));

        // 回归：直接验证 Discovery 选到 X 费牌（Whirlwind）时保留 -1 而非变成 0 费
        combat.selectionCtx = CardSelectionContext{
            {createCard(CardId::WHIRLWIND)}, SelectionPurpose::ADD_DISCOVERY_TO_HAND, 1, 1, 0};
        combat.currentPhase = StatePhase::WAITING_FOR_CARD_SELECTION;
        combat.hand.clear();
        PlayerActions::chooseCard(fx.engine, fx.flow, 0);
        REQUIRE(combat.hand.size() == 1);
        REQUIRE(combat.hand[0]->cardId == CardId::WHIRLWIND);
        REQUIRE(combat.hand[0]->getEffectiveCost() == -1);
    }
}
