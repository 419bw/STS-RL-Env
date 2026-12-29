#include <catch_amalgamated.hpp>
#include "src/engine/GameEngine.h"
#include "src/flow/CombatFlow.h"
#include "src/action/Actions.h"
#include "src/action/PlayerActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/relic/AbstractRelic.h"
#include "src/core/Queries.h"
#include "src/test/TestHelpers.h"

namespace {

TestHelpers::CombatFixture createQueryTestEngine(int monsterHp = 200) {
    auto fx = TestHelpers::makeReadyCombat(std::make_shared<Monster>("Target", monsterHp), 42);
    fx.engine.actionManager.addAction(std::make_unique<GainEnergyAction>(fx.engine.combatState->player, 2));
    fx.engine.actionManager.executeUntilBlocked(fx.engine, fx.flow);
    return fx;
}

class BlockPlayPower final : public AbstractPower {
public:
    BlockPlayPower() : AbstractPower("BlockPlay", -1, PowerType::DEBUFF) {}
    void onQuery(CanPlayCardQuery& query) override { query.canPlay = false; }
};

class DiscountRelic final : public AbstractRelic {
public:
    int delta;
    explicit DiscountRelic(int d) : AbstractRelic("Discount"), delta(d) {}
    void onQuery(CardCostQuery& query) override {
        query.cost = std::max(0, query.cost + delta);
    }
};

class NoDrawPower final : public AbstractPower {
public:
    NoDrawPower() : AbstractPower("NoDraw", -1, PowerType::DEBUFF) {}
    void onQuery(CanDrawQuery& query) override { query.canDraw = false; }
};

class HealBoostRelic final : public AbstractRelic {
public:
    float factor;
    explicit HealBoostRelic(float f) : AbstractRelic("HealBoost"), factor(f) {}
    void onQuery(HealAmountQuery& query) override {
        query.amount = static_cast<int>(query.amount * factor);
    }
};

class TestArtifactPower final : public AbstractPower {
public:
    explicit TestArtifactPower(int charges) : AbstractPower("Artifact", charges, PowerType::BUFF) {}
    void onQuery(PowerApplyQuery& query) override {
        if (query.power->type != PowerType::DEBUFF || getAmount() <= 0) return;
        query.cancelled = true;
        if (getAmount() == 1) {
            query.engine.actionManager.addActionToFront(
                std::make_unique<RemoveSpecificPowerAction>(getOwner(), shared_from_this()));
        } else {
            query.engine.actionManager.addActionToFront(
                std::make_unique<ReducePowerAction>(getOwner(), shared_from_this(), 1));
        }
    }
};

}  // namespace

TEST_CASE("PlayCard honors CanPlayCardQuery and CardCostQuery without mutating base cost", "[query][unit]") {
    SECTION("CanPlayCardQuery blocks play and leaves hand/energy untouched") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto strike = createCard(CardId::STRIKE);
        engine.combatState->hand.push_back(strike);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, engine.combatState->player, std::make_shared<BlockPlayPower>()));
        engine.actionManager.executeUntilBlocked(engine, flow);

        bool played = PlayerActions::playCard(engine, flow, strike, engine.combatState->monsters[0]);
        REQUIRE_FALSE(played);
        REQUIRE(engine.combatState->player->getEnergy() == 5);
        REQUIRE(engine.combatState->hand.size() == 1);
    }

    SECTION("CardCostQuery overrides spent energy without modifying card base cost") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        engine.combatState->player->addRelic(std::make_shared<DiscountRelic>(-1), engine);
        auto bash = createCard(CardId::BASH);
        int baseCost = bash->cost;
        engine.combatState->hand.push_back(bash);

        bool played = PlayerActions::playCard(engine, flow, bash, engine.combatState->monsters[0]);
        REQUIRE(played);
        REQUIRE(engine.combatState->player->getEnergy() == 5 - (baseCost - 1));
        REQUIRE(bash->cost == baseCost);
    }

    SECTION("costForTurn takes precedence over base cost") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto bash = createCard(CardId::BASH);
        bash->costForTurn = 0;
        engine.combatState->hand.push_back(bash);

        bool played = PlayerActions::playCard(engine, flow, bash, engine.combatState->monsters[0]);
        REQUIRE(played);
        REQUIRE(engine.combatState->player->getEnergy() == 5);
    }

    SECTION("unplayable status card cannot be played") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto wound = createCard(CardId::WOUND);
        engine.combatState->hand.push_back(wound);

        REQUIRE_FALSE(PlayerActions::playCard(engine, flow, wound, engine.combatState->monsters[0]));
        REQUIRE(engine.combatState->hand.size() == 1);
    }
}

TEST_CASE("CanDrawQuery, HealAmountQuery, and PowerApplyQuery gate combat actions", "[query][unit]") {
    SECTION("CanDrawQuery suppresses drawing") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        engine.combatState->drawPile.push_back(createCard(CardId::STRIKE));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, engine.combatState->player, std::make_shared<NoDrawPower>()));
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(1));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(engine.combatState->hand.empty());
        REQUIRE(engine.combatState->drawPile.size() == 1);
    }

    SECTION("HealAmountQuery scales healing and skips dead targets") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto p = engine.combatState->player;
        p->addRelic(std::make_shared<HealBoostRelic>(1.5f), engine);
        p->current_hp = 50;
        engine.actionManager.addAction(std::make_unique<HealAction>(p, 10));

        auto deadMonster = engine.combatState->monsters[0];
        deadMonster->current_hp = 0;
        engine.actionManager.addAction(std::make_unique<HealAction>(deadMonster, 20));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(p->current_hp == 65);
        REQUIRE(deadMonster->current_hp == 0);
    }

    SECTION("PowerApplyQuery negates debuff and decrements/removes charge via queue") {
        auto fx = createQueryTestEngine();
        auto& engine = fx.engine;
        auto& flow = fx.flow;
        auto target = engine.combatState->monsters[0];
        auto artifact = std::make_shared<TestArtifactPower>(2);
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(target, target, artifact));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target, createPower(PowerId::VULNERABLE, 2)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target, createPower(PowerId::WEAK, 1)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target, createPower(PowerId::VULNERABLE, 1)));
        engine.actionManager.executeUntilBlocked(engine, flow);

        REQUIRE(target->getPower(PowerId::VULNERABLE) != nullptr);
        REQUIRE(target->getPower(PowerId::VULNERABLE)->getAmount() == 1);
        REQUIRE(target->getPower(PowerId::WEAK) == nullptr);
        REQUIRE(target->getPowerCount() == 1);
    }
}

TEST_CASE("MakeTempCardAction overflows full hand to discard without discard event", "[action][unit]") {
    auto fx = createQueryTestEngine();
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    int discardEvents = 0;
    engine.eventBus.subscribe(EventType::ON_CARD_DISCARDED, [&](GameEngine&, void*) {
        ++discardEvents;
        return true;
    });

    for (int i = 0; i < 10; ++i) {
        engine.combatState->hand.push_back(createCard(CardId::STRIKE));
    }
    engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
        createCard(CardId::WOUND), PileType::HAND, 2));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(engine.combatState->hand.size() == 10);
    REQUIRE(engine.combatState->discardPile.size() == 2);
    REQUIRE(discardEvents == 0);
}

TEST_CASE("Block and power events fire only on meaningful state transitions", "[event][unit]") {
    auto fx = createQueryTestEngine();
    auto& engine = fx.engine;
    auto& flow = fx.flow;
    auto target = engine.combatState->monsters[0];

    int gained = 0;
    int broken = 0;
    int applied = 0;
    engine.eventBus.subscribe(EventType::ON_BLOCK_GAINED, [&](GameEngine&, void*) { ++gained; return true; });
    engine.eventBus.subscribe(EventType::ON_BLOCK_BROKEN, [&](GameEngine&, void*) { ++broken; return true; });
    engine.eventBus.subscribe(EventType::ON_POWER_APPLIED, [&](GameEngine&, void*) { ++applied; return true; });

    engine.actionManager.addAction(std::make_unique<GainBlockAction>(target, 0));
    engine.actionManager.addAction(std::make_unique<GainBlockAction>(target, 5));
    engine.actionManager.addAction(std::make_unique<DamageAction>(engine.combatState->player, target, 3));
    engine.actionManager.addAction(std::make_unique<DamageAction>(engine.combatState->player, target, 4));
    engine.actionManager.addAction(std::make_unique<DamageAction>(engine.combatState->player, target, 2));
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        engine.combatState->player, target, createPower(PowerId::STRENGTH, 2)));
    engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
        engine.combatState->player, target, createPower(PowerId::STRENGTH, -2)));
    engine.actionManager.executeUntilBlocked(engine, flow);

    REQUIRE(gained == 1);
    REQUIRE(broken == 1);
    REQUIRE(applied == 2);
    REQUIRE(target->getPower(PowerId::STRENGTH) == nullptr);
}
