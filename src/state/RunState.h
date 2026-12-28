#pragma once

#include <memory>
#include <vector>
#include <string>
#include <optional>
#include "src/core/RandomManager.h"
#include "src/character/Character.h"
#include "src/card/AbstractCard.h"
#include "src/generated/AscensionData.gen.h"
#include "src/generated/CharacterData.gen.h"
#include "src/generated/EncounterData.gen.h"
#include "src/map/MapRenderer.h"

enum class RunPhase {
    MAP,
    COMBAT,
    REWARD,
    REST,
    DECK_SELECT,
    RUN_OVER
};

enum class DeckSelectPurpose {
    UPGRADE,
    REMOVE,
    TRANSFORM
};

// 局外卡组选牌上下文（商店删牌、事件/神龛改牌、空鸟笼/星盘共用）
struct DeckSelectContext {
    DeckSelectPurpose purpose = DeckSelectPurpose::UPGRADE;
    RunPhase returnPhase = RunPhase::MAP;
    std::vector<size_t> candidateIndices;
    int minSelection = 1;
    int maxSelection = 1;
};

// 战斗/事件奖励上下文（未来扩展：遗物/药水掉落位、歌唱碗 +2 最大生命选项）
struct RewardContext {
    int gold = 0;
    bool goldClaimed = false;
    std::vector<std::shared_ptr<AbstractCard>> cardChoices;
    bool cardClaimed = false;
};

// ==========================================
// RunState - 持久层（一整局游戏）
//
// 生命周期：Act 1 → 通关心脏
//
// 包含内容：
// - masterDeck: 玩家总卡组（不是战斗中的抽牌堆）
// - gold/keys: 经济系统
// - relics/potions: 永久增益
// - currentHp/maxHp: 跨战斗继承的生命值
// - currentAct/currentFloor: 进度
// - rng: 地图生成和掉落用的 RNG
//
// 设计原则：
// - 纯数据容器，无业务逻辑
// - 战斗内获得的临时卡牌不存储在此
// - 药水消耗后直接从此列表移除
// ==========================================

class RunState {
public:
    // ==========================================
    // 日志开关
    // ==========================================
    bool enableLogging = true;

    // ==========================================
    // 玩家数据（持有 relics）
    // ==========================================
    std::shared_ptr<Player> player;

    // ==========================================
    // 经济系统
    // ==========================================
    int gold = 0;
    int keys = 0;

    // ==========================================
    // 永久卡组（不是战斗中的抽牌堆）
    // ==========================================
    std::vector<std::shared_ptr<AbstractCard>> masterDeck;

    // ==========================================
    // 进度
    // ==========================================
    unsigned int runSeed = 1337;
    int currentAct = 1;
    int currentFloor = 0;
    int ascensionLevel = 0;
    CharacterId characterId = CharacterId::IRONCLAD;
    RunPhase phase = RunPhase::MAP;
    NodeType currentNodeType = NodeType::NONE;
    bool isVictory = false;
    bool lastCombatEarnedReward = false;

    // 奖励保底状态（与原版 cardBlizzRandomizer 符号相反：正偏移提高稀有概率）
    int rareCardOffset = kEconomyConfig.rareCardOffsetInit;
    int potionChance = kEconomyConfig.potionChanceInit;
    std::optional<RewardContext> rewardCtx = std::nullopt;
    std::optional<DeckSelectContext> deckSelectCtx = std::nullopt;

    // 地图与当前位置（currentMapY == -1 表示尚未进入第 0 层）
    MapData map;
    int currentMapX = -1;
    int currentMapY = -1;

    // 当前 Act 的遭遇队列与游标（由 EncounterSystem::generateActEncounters 填充）
    std::vector<EncounterId> monsterList;   // weak + firstStrong + strong
    size_t monsterListIndex = 0;
    std::vector<EncounterId> eliteList;
    size_t eliteListIndex = 0;
    std::vector<EncounterId> bossList;
    size_t bossListIndex = 0;

    // ==========================================
    // 随机数（用于地图生成和掉落）
    // ==========================================
    RandomManager rng;

    // ==========================================
    // 药水（战斗中消耗后全局消失）
    // ==========================================
    std::vector<std::shared_ptr<AbstractPotion>> potions;

    // ==========================================
    // 构造函数
    // ==========================================
    RunState(unsigned int seed = 1337);

    // ==========================================
    // 核心接口
    // ==========================================

    // 检查玩家是否死亡
    bool isDead() const { return player->current_hp <= 0; }
};
