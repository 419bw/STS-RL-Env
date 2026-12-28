#pragma once

#include <cstddef>
#include <memory>
#include <vector>
#include "src/flow/CombatFlow.h"
#include "src/generated/CharacterData.gen.h"
#include "src/state/RunState.h"

class AbstractCard;
class GameEngine;
class RunState;

struct MapCoord {
    int x = -1;
    int y = -1;
};

// ==========================================
// RunFlow - 宏观局内流程控制器（对称 CombatFlow）
//
// 局内阶段：MAP / COMBAT / REWARD / REST / RUN_OVER
// 边界铁律：RunPhase 跳转只归 RunFlow 管；未来 EventBus 局外遗物回调
// 只改数值或往 RunState 填上下文（如捕梦网塞 rewardCtx），不得直接改 phase。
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

    // --- 统一局外状态写入口（供奖励/篝火/商店/事件共用，便于遗物单点拦截） ---
    static void gainGold(GameEngine& engine, int amount);
    static void addCardToMasterDeck(GameEngine& engine, std::shared_ptr<AbstractCard> card);
    static int loseHpOutOfCombat(GameEngine& engine, int amount);

    // --- REWARD 阶段操作（同步写回 RunState，不走 ActionManager 队列） ---
    bool claimGold(GameEngine& engine);
    bool pickRewardCard(GameEngine& engine, int index);  // -1 表示跳过
    bool leaveReward(GameEngine& engine);

    // --- REST（篝火）阶段操作（未来铲子/烟斗/壶铃等新选项走 RestOptionsQuery） ---
    std::vector<size_t> getUpgradeableDeckIndices(const RunState& runState) const;
    bool restHeal(GameEngine& engine);
    bool restUpgradeCard(GameEngine& engine, size_t deckIndex);

    // --- DECK_SELECT 局外卡组选牌（升级/删牌/变化，结束后回到 returnPhase） ---
    bool openDeckSelect(GameEngine& engine,
                        DeckSelectPurpose purpose,
                        RunPhase returnPhase,
                        int minSelection = 1,
                        int maxSelection = 1);
    bool completeDeckSelect(GameEngine& engine, const std::vector<int>& choiceIndices);
    bool cancelDeckSelect(GameEngine& engine);

    CombatFlow& getCombatFlow() { return combatFlow_; }
    const CombatFlow& getCombatFlow() const { return combatFlow_; }

private:
    void finalizeCombat(GameEngine& engine);

    CombatFlow combatFlow_;
};
