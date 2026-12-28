#pragma once

#include <memory>
#include <vector>
#include "src/generated/EncounterData.gen.h"

class Monster;
class RunState;
struct RandomManager;

namespace EncounterSystem {

// 生成指定 Act 的遭遇队列（weak + firstStrong + strong / elite / boss），使用 rng.monsterRng
void generateActEncounters(RunState& runState, int act);

// 实例化一场遭遇的怪物列表（随机编组走 rng.miscRng，区间血量走 rng.monsterHpRng）
std::vector<std::shared_ptr<Monster>> spawnEncounter(
    EncounterId id,
    int ascensionLevel,
    RandomManager& rng);

}  // namespace EncounterSystem
