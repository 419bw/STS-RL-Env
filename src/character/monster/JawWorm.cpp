#include "JawWorm.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/utils/Logger.h"
#include "src/generated/MonsterData.gen.h"

JawWorm::JawWorm(int ascensionLevel)
    : Monster(getMonsterDef(MonsterId::JAW_WORM).name, 42),
      brain_(std::make_shared<JawWormBrain>(ascensionLevel)) {
    setBrain(brain_);
    initializeStats(ascensionLevel);
}

void JawWorm::initializeStats(int ascensionLevel) {
    int asc = std::max(0, std::min(20, ascensionLevel));
    const MonsterDef& def = getMonsterDef(MonsterId::JAW_WORM);
    // 无 RNG 构造默认取区间中值；Phase 3 spawnEncounter 将用 monsterHpRng 在 [hpMin, hpMax] 掷值
    max_hp = (def.hpMin[asc] + def.hpMax[asc]) / 2;
    current_hp = max_hp;
    brain_->initializeStats(asc);
    bellowStr = kJawWormMoves.bellowStr[asc];
}

void JawWorm::executeSpecialIntent(GameEngine& engine) {
    auto& combat = *engine.combatState;
    const Intent& intent = getRealIntent();
    if (intent.move_id == JawWormBrain::BELLOW) {
        STS_LOG(combat, "    [" << name << "] BELLOW，获得护盾 + 力量\n");
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            shared_from_this(), intent.effect_value));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            shared_from_this(), shared_from_this(), std::make_shared<StrengthPower>(bellowStr)));
    }
}
