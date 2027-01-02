#include "src/state/CombatState.h"
#include "src/action/AbstractAction.h"
#include "src/core/RandomManager.h"
#include "src/utils/Logger.h"
#include "src/state/RunState.h"
#include "src/engine/GameEngine.h"
#include <algorithm>

// ==========================================
// CombatState 构造函数
// ==========================================
CombatState::CombatState(unsigned int seed)
    : combatRng(seed) {
}

CombatState::CombatState(RandomManager rng)
    : combatRng(std::move(rng)) {
}

// ==========================================
// cleanup - 战斗结束清理
//
// 清理所有战斗临时状态：
// - 清理玩家身上的临时 Power（触发 onRemove）
// - 重置玩家 block
// - 清空所有牌堆与战斗标志
//
// 注意：
// - HP 已在战斗中被直接修改，无需重置
// - 不清理 player 引用（指向 RunState）
// ==========================================
std::optional<size_t> CombatState::removeMonsterSilently(
    GameEngine& engine,
    const std::shared_ptr<Monster>& monster) {
    if (!monster) return std::nullopt;
    auto it = std::find(monsters.begin(), monsters.end(), monster);
    if (it == monsters.end()) return std::nullopt;

    size_t idx = static_cast<size_t>(it - monsters.begin());
    monster->isEscaped = true;
    monster->clearPowers(engine);
    monsters.erase(it);
    return idx;
}

size_t CombatState::spawnMonster(
    GameEngine& engine,
    std::shared_ptr<Monster> monster,
    size_t pos) {
    pos = std::min(pos, monsters.size());
    monsters.insert(monsters.begin() + static_cast<ptrdiff_t>(pos), monster);
    monster->usePreBattleAction(engine);
    return pos;
}

void CombatState::cleanup(GameEngine& engine) {
    if (player) {
        player->clearPowers(engine);
        player->block = 0;
        player->resetEnergy(player->getMaxEnergy());
    }
    for (auto& monster : monsters) {
        if (monster) {
            monster->clearPowers(engine);
        }
    }

    hand.clear();
    discardPile.clear();
    exhaustPile.clear();
    drawPile.clear();
    limbo.clear();
    monsters.clear();
    selectionCtx = std::nullopt;
    currentPhase = StatePhase::BATTLE_START;
    isPlayerDead = false;
    isPlayerEscaped = false;
    isMonsterDead = false;
    hasKilledMonster = false;
    turnCount = 0;
    cardsPlayedThisTurn = 0;
    isPlayerTurn = false;
}

// ==========================================
// createFromRun - 从 RunState 创建 CombatState
//
// 战斗初始化协议：
// 1. 创建 CombatState，初始化战斗 RNG
// 2. 玩家引用指向 RunState.player（不拷贝！）
// 3. 添加怪物
// 4. 深拷贝 masterDeck 到 discardPile
//
// 关键设计：
// - player 是引用而非拷贝，HP 直接写回 RunState
// - 卡牌必须深拷贝，防止战斗修改污染 masterDeck
// ==========================================
std::unique_ptr<CombatState> CombatState::createFromRun(
    RunState& runState,
    std::shared_ptr<Monster> monster,
    unsigned int seed) {
    return createFromRun(runState, std::vector<std::shared_ptr<Monster>>{std::move(monster)}, seed);
}

std::unique_ptr<CombatState> CombatState::createFromRun(
    RunState& runState,
    std::vector<std::shared_ptr<Monster>> monsters,
    unsigned int seed) {
    return createFromRun(runState, std::move(monsters), RandomManager(seed));
}

std::unique_ptr<CombatState> CombatState::createFromRun(
    RunState& runState,
    std::vector<std::shared_ptr<Monster>> monsters,
    RandomManager rng) {

    auto combat = std::make_unique<CombatState>(std::move(rng));
    combat->enableLogging = runState.enableLogging;

    // 1. 玩家引用（不拷贝！开战能量归零，交给第 1 回合 RechargeEnergyAction 恢复，避免冰淇淋开战翻倍）
    combat->player = runState.player;
    if (combat->player) {
        combat->player->resetEnergy(0);
    }

    // 2. 怪物列表
    combat->monsters = std::move(monsters);

    // 3. 深拷贝 masterDeck → 弃牌堆
    combat->discardPile = deepCopyDeck(runState.masterDeck);

    return combat;
}

// ==========================================
// deepCopyDeck - 深拷贝卡牌
//
// 使用 CloneableCard::clone() 进行深拷贝
// 确保每张卡牌都是独立的副本
// ==========================================
std::vector<std::shared_ptr<AbstractCard>> CombatState::deepCopyDeck(
    const std::vector<std::shared_ptr<AbstractCard>>& masterDeck) {
    std::vector<std::shared_ptr<AbstractCard>> result;
    result.reserve(masterDeck.size());
    for (const auto& card : masterDeck) {
        result.push_back(card->clone());
    }
    return result;
}
