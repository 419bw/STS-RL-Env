#include "src/system/EncounterSystem.h"
#include "src/state/RunState.h"
#include "src/character/Monsters.h"
#include "src/core/RandomManager.h"
#include "src/generated/MonsterData.gen.h"
#include <algorithm>
#include <random>

namespace {

template <typename Entry>
const Entry& rollWeighted(const Entry* entries, size_t count, std::mt19937& rng) {
    float total = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        total += entries[i].weight;
    }
    float pick = std::uniform_real_distribution<float>(0.0f, total)(rng);
    float acc = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        acc += entries[i].weight;
        if (pick < acc) {
            return entries[i];
        }
    }
    return entries[count - 1];
}

bool isExcluded(const ActEncounterPoolsDef& pools, EncounterId prev, EncounterId candidate) {
    for (size_t i = 0; i < pools.exclusionCount; ++i) {
        if (pools.exclusions[i].prev == prev) {
            const auto& ex = pools.exclusions[i];
            for (size_t j = 0; j < ex.bannedCount; ++j) {
                if (ex.banned[j] == candidate) {
                    return true;
                }
            }
            return false;
        }
    }
    return false;
}

void populateEncounterList(std::vector<EncounterId>& out,
                           const EncounterPoolEntry* entries,
                           size_t entryCount,
                           int count,
                           bool isElite,
                           std::mt19937& rng) {
    for (int i = 0; i < count; ++i) {
        EncounterId cand = rollWeighted(entries, entryCount, rng).id;
        if (!out.empty()) {
            if (cand == out.back()) {
                --i;
                continue;
            }
            if (!isElite && out.size() > 1 && cand == out[out.size() - 2]) {
                --i;
                continue;
            }
        }
        out.push_back(cand);
    }
}

void populateFirstStrongEnemy(std::vector<EncounterId>& monsterList,
                              const ActEncounterPoolsDef& pools,
                              std::mt19937& rng) {
    EncounterId lastWeak = monsterList.back();
    while (true) {
        EncounterId cand = rollWeighted(pools.strong, pools.strongSize, rng).id;
        if (!isExcluded(pools, lastWeak, cand)) {
            monsterList.push_back(cand);
            return;
        }
    }
}

}  // namespace

namespace EncounterSystem {

void generateActEncounters(RunState& runState, int act) {
    const ActEncounterPoolsDef& pools = getActEncounterPoolsDef(act);
    auto& monsterRng = runState.rng.monsterRng;

    runState.monsterList.clear();
    runState.monsterListIndex = 0;
    runState.eliteList.clear();
    runState.eliteListIndex = 0;
    runState.bossList.clear();
    runState.bossListIndex = 0;

    populateEncounterList(runState.monsterList, pools.weak, pools.weakSize, pools.weakCount, false, monsterRng);
    populateFirstStrongEnemy(runState.monsterList, pools, monsterRng);
    populateEncounterList(runState.monsterList, pools.strong, pools.strongSize, pools.strongCount, false, monsterRng);
    populateEncounterList(runState.eliteList, pools.elite, pools.eliteSize, pools.eliteCount, true, monsterRng);

    std::vector<EncounterPoolEntry> remainingBoss(pools.boss, pools.boss + pools.bossSize);
    while (!remainingBoss.empty()) {
        const EncounterPoolEntry& chosen = rollWeighted(remainingBoss.data(), remainingBoss.size(), monsterRng);
        size_t idx = static_cast<size_t>(&chosen - remainingBoss.data());
        runState.bossList.push_back(chosen.id);
        remainingBoss.erase(remainingBoss.begin() + static_cast<std::ptrdiff_t>(idx));
    }
}

std::vector<std::shared_ptr<Monster>> spawnEncounter(
    EncounterId id,
    int ascensionLevel,
    RandomManager& rng) {
    int asc = std::max(0, std::min(20, ascensionLevel));
    const EncounterDef& def = getEncounterDef(id);

    std::vector<MonsterId> monsterIds;
    if (def.variantCount > 0) {
        size_t varIdx = std::uniform_int_distribution<size_t>(0, def.variantCount - 1)(rng.miscRng);
        const auto& var = def.variants[varIdx];
        monsterIds.assign(var.monsters, var.monsters + var.count);
    } else {
        for (size_t i = 0; i < def.slotCount; ++i) {
            const auto& slot = def.slots[i];
            switch (slot.kind) {
                case EncounterSlotKind::FIXED:
                    monsterIds.push_back(slot.monster);
                    break;
                case EncounterSlotKind::PICK_ONE:
                    monsterIds.push_back(rollWeighted(slot.picks, slot.pickCount, rng.miscRng).monster);
                    break;
                case EncounterSlotKind::PICK_GROUP: {
                    std::vector<MonsterId> pool(slot.pool, slot.pool + slot.poolCount);
                    for (uint8_t k = 0; k < slot.groupCount; ++k) {
                        size_t pick = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng.miscRng);
                        monsterIds.push_back(pool[pick]);
                        pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(pick));
                    }
                    break;
                }
            }
        }
    }

    std::vector<std::shared_ptr<Monster>> result;
    result.reserve(monsterIds.size());
    for (MonsterId mid : monsterIds) {
        auto monster = createMonster(mid, asc);
        const MonsterDef& mdef = getMonsterDef(mid);
        int hpMin = mdef.hpMin[asc];
        int hpMax = mdef.hpMax[asc];
        int rolledHp = (hpMin == hpMax)
            ? hpMin
            : std::uniform_int_distribution<int>(hpMin, hpMax)(rng.monsterHpRng);
        monster->max_hp = rolledHp;
        monster->current_hp = rolledHp;
        result.push_back(std::move(monster));
    }
    return result;
}

}  // namespace EncounterSystem
