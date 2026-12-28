#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/DeckActions.h"
#include "src/action/LambdaAction.h"
#include "src/action/PowerActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/system/DeckSystem.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { DIVIDER = 1, TACKLE = 2, INFLAME = 3, SEAR = 4, ACTIVATE = 5, INFERNO = 6 };

class HexaghostBrain final : public IntentBrain {
public:
    explicit HexaghostBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        tackleDmg_ = kHexaghostMoves.tackleDmg[asc_];
        searDmg_ = kHexaghostMoves.searDmg[asc_];
        infernoDmg_ = kHexaghostMoves.infernoDmg[asc_];
        inflameBlock_ = kHexaghostMoves.inflameBlock[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        activated_ = false;
        dividerPending_ = false;
        dividerDmg_ = 0;
        orbActiveCount_ = 0;
    }

    void setDividerReady(int dmg) {
        dividerDmg_ = dmg;
        dividerPending_ = true;
    }

    Intent decide(CombatState& combat, Monster*) override {
        if (!activated_) {
            activated_ = true;
            recordMoveId(ACTIVATE);
            return Intent::unknown().withMove(ACTIVATE, "Activate");
        }
        if (dividerPending_) {
            dividerPending_ = false;
            orbActiveCount_ = 0;
            recordMoveId(DIVIDER);
            return Intent::attack(dividerDmg_, 6, combat.player).withMove(DIVIDER, "Divider");
        }

        int step = orbActiveCount_;
        orbActiveCount_ = (orbActiveCount_ + 1) % 7;
        switch (step) {
            case 0:
            case 2:
            case 5:
                recordMoveId(SEAR);
                return Intent::attackDebuff(searDmg_, 1, combat.player).withMove(SEAR, "Sear");
            case 1:
            case 4:
                recordMoveId(TACKLE);
                return Intent::attack(tackleDmg_, 2, combat.player).withMove(TACKLE, "Tackle");
            case 3:
                recordMoveId(INFLAME);
                return Intent::defendBuff(inflameBlock_).withMove(INFLAME, "Inflame");
            default:
                recordMoveId(INFERNO);
                return Intent::attackDebuff(infernoDmg_, 6, combat.player).withMove(INFERNO, "Inferno");
        }
    }

private:
    int asc_ = 0;
    int tackleDmg_ = 0;
    int searDmg_ = 0;
    int infernoDmg_ = 0;
    int inflameBlock_ = 0;
    bool activated_ = false;
    bool dividerPending_ = false;
    int dividerDmg_ = 0;
    int orbActiveCount_ = 0;
};

class Hexaghost final : public Monster {
public:
    explicit Hexaghost(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::HEXAGHOST).name, 0, MonsterId::HEXAGHOST),
          brain_(std::make_shared<HexaghostBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::HEXAGHOST);
        max_hp = def.hpMin[asc];
        current_hp = max_hp;
        searBurnCount_ = kHexaghostMoves.searBurnCount[asc];
        inflameStr_ = kHexaghostMoves.inflameStr[asc];
    }

    void executeSpecialIntent(GameEngine& engine) override {
        int move = getRealIntent().move_id;
        auto self = shared_from_this();
        if (move == ACTIVATE) {
            int dmg = engine.combatState->player->current_hp / 12 + 1;
            brain_->setDividerReady(dmg);
        } else if (move == SEAR) {
            auto burn = createCard(CardId::BURN);
            if (burnUpgraded_) {
                burn->upgrade();
            }
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                burn, PileType::DISCARD_PILE, searBurnCount_));
        } else if (move == INFLAME) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                self, self, createPower(PowerId::STRENGTH, inflameStr_)));
        } else if (move == INFERNO) {
            burnUpgraded_ = true;
            engine.actionManager.addAction(LambdaAction::make(
                self,
                [](GameEngine& eng, Character*) {
                    // 对齐原版 BurnIncreaseAction：只升级弃牌堆和抽牌堆的 Burn，再往弃牌堆加 3 张 Burn+
                    for (auto* pile : {&eng.combatState->discardPile, &eng.combatState->drawPile}) {
                        for (auto& c : *pile) {
                            if (c->cardId == CardId::BURN && !c->upgraded) {
                                c->upgrade();
                            }
                        }
                    }
                    for (int i = 0; i < 3; ++i) {
                        auto b = createCard(CardId::BURN);
                        b->upgrade();
                        DeckSystem::addCardToPile(eng, b, PileType::DISCARD_PILE);
                    }
                }));
        }
    }

private:
    std::shared_ptr<HexaghostBrain> brain_;
    int searBurnCount_ = 0;
    int inflameStr_ = 0;
    bool burnUpgraded_ = false;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_HEXAGHOST(int ascensionLevel) {
    return std::make_shared<Hexaghost>(ascensionLevel);
}
