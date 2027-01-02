#include "src/engine/GameEngine.h"
#include "src/action/ActionManager.h"
// 仅在 .cpp 引入以承载跨局内/局外的固定优先级复活逻辑，避免 CombatFlow 反向依赖 RunActions
#include "src/potion/AbstractPotion.h"

// ==========================================
// GameEngine 构造函数
// ==========================================
GameEngine::GameEngine() = default;

GameEngine::~GameEngine() = default;

// ==========================================
// startNewRun - 开始新游戏
//
// 初始化持久层，创建玩家初始状态
// ==========================================
void GameEngine::startNewRun(unsigned int seed) {
    if (combatState) {
        combatState->cleanup(*this);
        combatState.reset();
    }
    actionManager.actionQueue.clear();
    actionManager.currentAction.reset();
    eventBus.clear();
    runState = std::make_shared<RunState>(seed);
}

// ==========================================
// startCombat - 进入战斗
//
// 1. 从 runState 克隆玩家数据到 combatState
// 2. 初始化战斗 RNG
// 3. 洗牌并抽初始手牌
// 4. 注册遗物效果到 eventBus
// ==========================================
void GameEngine::startCombat(std::shared_ptr<Monster> monster) {
    // 暂借 miscRng 派生单场战斗种子（避免消耗其他流）；接入 RunFlow 后改为按 runSeed + currentFloor 初始化
    combatState = CombatState::createFromRun(*runState, monster, runState->rng.miscRng());
}

void GameEngine::startCombat(std::vector<std::shared_ptr<Monster>> monsters) {
    combatState = CombatState::createFromRun(*runState, std::move(monsters), runState->rng.miscRng());
}

void GameEngine::startCombat(std::vector<std::shared_ptr<Monster>> monsters, RandomManager combatRng) {
    combatState = CombatState::createFromRun(*runState, std::move(monsters), std::move(combatRng));
}

// ==========================================
// endCombat - 结束战斗
//
// 1. 清理 combatState 临时状态
// 2. 将战斗结果写回 runState（如有奖励）
// 3. 销毁 combatState
// ==========================================
void GameEngine::endCombat() {
    if (combatState) {
        combatState->cleanup(*this);
        combatState.reset();
    }
    actionManager.actionQueue.clear();
    actionManager.currentAction.reset();
}

bool GameEngine::tryRevivePlayer() {
    if (!runState || !runState->player || !runState->player->isDead()) {
        return false;
    }
    for (auto it = runState->potions.begin(); it != runState->potions.end(); ++it) {
        if (!*it) continue;
        int healAmt = (*it)->reviveHealAmount(*runState->player);
        if (healAmt > 0) {
            runState->potions.erase(it);
            runState->player->heal(healAmt);
            return !runState->player->isDead();
        }
    }
    return false;
}

// ==========================================
// tick - 主循环推进
//
// 由外部主循环调用，推动游戏时间流逝
// 委托给 CombatFlow 处理战斗流程
// ==========================================
void GameEngine::tick() {
    if (combatState) {
        // 战斗流程由 CombatFlow 驱动
    }
}
