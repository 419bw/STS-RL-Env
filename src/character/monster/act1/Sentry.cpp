#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/action/DeckActions.h"
#include "src/action/PowerActions.h"
#include "src/card/Cards.h"
#include "src/power/Powers.h"
#include "src/intent/IntentBrain.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>

namespace {

enum MoveId { BOLT = 3, BEAM = 4 };

class SentryBrain final : public IntentBrain {
public:
    explicit SentryBrain(int ascensionLevel) {
        initializeStats(ascensionLevel);
    }

    void initializeStats(int ascensionLevel) override {
        asc_ = std::max(0, std::min(20, ascensionLevel));
        beamDmg_ = kSentryMoves.beamDmg[asc_];
    }

    void reset() override {
        IntentBrain::reset();
        firstMove_ = true;
    }

    Intent decide(CombatState& combat, Monster* owner) override {
        int move;
        if (firstMove_) {
            firstMove_ = false;
            size_t idx = 0;
            for (size_t i = 0; i < combat.monsters.size(); ++i) {
                if (combat.monsters[i].get() == owner) {
                    idx = i;
                    break;
                }
            }
            move = (idx % 2 == 0) ? BOLT : BEAM;
        } else {
            move = lastMove(BOLT) ? BEAM : BOLT;
        }

        recordMoveId(move);
        if (move == BOLT) {
            return Intent::debuff(combat.player).withMove(BOLT, "Bolt");
        }
        return Intent::attack(beamDmg_, 1, combat.player).withMove(BEAM, "Beam");
    }

private:
    int asc_ = 0;
    int beamDmg_ = 0;
    bool firstMove_ = true;
};

class Sentry final : public Monster {
public:
    explicit Sentry(int ascensionLevel)
        : Monster(getMonsterDef(MonsterId::SENTRY).name, 0, MonsterId::SENTRY),
          brain_(std::make_shared<SentryBrain>(ascensionLevel)) {
        setBrain(brain_);
        int asc = std::max(0, std::min(20, ascensionLevel));
        const MonsterDef& def = getMonsterDef(MonsterId::SENTRY);
        max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
        current_hp = max_hp;
        dazedAmt_ = kSentryMoves.dazedAmt[asc];
    }

    void usePreBattleAction(GameEngine& engine) override {
        auto self = std::static_pointer_cast<Monster>(shared_from_this());
        engine.actionManager.addAction(
            std::make_unique<ApplyPowerAction>(self, self, createPower(PowerId::ARTIFACT, 1)));
    }

    void executeSpecialIntent(GameEngine& engine) override {
        if (getRealIntent().move_id == BOLT) {
            engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                createCard(CardId::DAZED), PileType::DISCARD_PILE, dazedAmt_));
        }
    }

private:
    std::shared_ptr<SentryBrain> brain_;
    int dazedAmt_ = 0;
};

}  // namespace

std::shared_ptr<Monster> makeMonster_SENTRY(int ascensionLevel) {
    return std::make_shared<Sentry>(ascensionLevel);
}
