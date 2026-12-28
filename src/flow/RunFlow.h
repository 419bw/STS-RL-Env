#pragma once

#include <vector>
#include "src/flow/CombatFlow.h"
#include "src/generated/CharacterData.gen.h"

class GameEngine;
class RunState;

struct MapCoord {
    int x = -1;
    int y = -1;
};

// ==========================================
// RunFlow - 宏观局内流程控制器（对称 CombatFlow）
//
// 最小主干：MAP <-> COMBAT -> Boss -> RUN_OVER
// 负责地图选点、按楼层 RNG 派生、遭遇刷怪、战斗生命周期收口与重开清理
// ==========================================
class RunFlow {
public:
    static constexpr int kBossLayer = 15;

    // 初始化新局：清空上局引擎残留、注册基础规则、生成地图与遭遇队列
    void startNewRun(GameEngine& engine,
                     unsigned int seed,
                     int ascensionLevel = 0,
                     CharacterId characterId = CharacterId::IRONCLAD);

    // 查询当前可达的下一层节点（y == kBossLayer 表示 Boss 节点）
    std::vector<MapCoord> getReachableNodes(const RunState& runState) const;

    // 进入指定可达节点；战斗节点按 runSeed + currentFloor 派生独立楼层 RNG
    bool enterNode(GameEngine& engine, int x, int y);

    // 推进局内流程（COMBAT 阶段委托给 CombatFlow，并在 BATTLE_END 时完成清理与跳转）
    void tick(GameEngine& engine);

    CombatFlow& getCombatFlow() { return combatFlow_; }
    const CombatFlow& getCombatFlow() const { return combatFlow_; }

private:
    void finalizeCombat(GameEngine& engine);

    CombatFlow combatFlow_;
};
