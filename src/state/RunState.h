#pragma once

#include <bitset>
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
#include "src/generated/EventData.gen.h"
#include "src/generated/PotionData.gen.h"
#include "src/generated/RelicData.gen.h"
#include "src/map/MapRenderer.h"

enum class RunPhase {
    MAP,
    COMBAT,
    REWARD,
    REST,
    TREASURE,
    SHOP,
    EVENT,
    DECK_SELECT,
    RUN_OVER
};

struct EventOption {
    int id = 0;
    std::string label;
    bool enabled = true;
};

// 事件纯数据上下文（零闭包，支持快照与 RL 并行）
struct EventContext {
    EventId eventId = EventId::NONE;
    int stage = 0;
    int attempts = 0;
    int auxValue = 0;   // 存随机数值/精英槽位等事件内状态
    int auxValue2 = 0;  // 备用字段（如 Dead Adventurer 已领奖励位掩码 / Match and Keep 已配对位掩码）
    int auxValue3 = 0;  // 备用字段（如 WeMeetAgain 选中卡牌下标）
    std::vector<CardId> matchBoard;
    std::vector<EventOption> options;
};

enum class ChestSize {
    SMALL,
    MEDIUM,
    LARGE
};

// 宝箱房上下文（未来蓝宝石钥匙/诅咒钥匙可在此拦截）
struct TreasureContext {
    ChestSize chestSize = ChestSize::SMALL;
    bool opened = false;
    int gold = 0;
    RelicRarity relicTier = RelicRarity::COMMON;
};

struct ShopCardSlot {
    std::shared_ptr<AbstractCard> card;
    int price = 0;
    bool onSale = false;
    bool purchased = false;
};

struct ShopRelicSlot {
    RelicId relic = RelicId::NONE;
    int price = 0;
    bool purchased = false;
};

struct ShopPotionSlot {
    PotionId potion = PotionId::NONE;
    int price = 0;
    bool purchased = false;
};

// 商店上下文（无色卡槽待无色卡池扩充后补充）
struct ShopContext {
    std::vector<ShopCardSlot> cards;
    std::vector<ShopRelicSlot> relics;
    std::vector<ShopPotionSlot> potions;
    int cardRemovalPrice = 0;
    bool cardRemovalAvailable = true;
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

struct PotionRewardSlot {
    PotionId potion = PotionId::NONE;
    bool claimed = false;
};

// 战斗/宝箱/事件奖励上下文（未来扩展：歌唱碗 +2 最大生命选项）
struct RewardContext {
    int gold = 0;
    bool goldClaimed = false;
    RelicId relic = RelicId::NONE;
    bool relicClaimed = false;
    std::vector<std::shared_ptr<AbstractCard>> cardChoices;
    bool cardClaimed = false;
    bool eliteCardReward = false;
    std::vector<PotionRewardSlot> potions;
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
    int cardRemovalCost = kEconomyConfig.cardRemovalBaseCost;
    int eventMonsterChance = kEconomyConfig.eventMonsterChanceInit;
    int eventShopChance = kEconomyConfig.eventShopChanceInit;
    int eventTreasureChance = kEconomyConfig.eventTreasureChanceInit;
    std::vector<EventId> eventList;
    // 跨幕时按原版会重新填充洗牌；接入 Act 2/3 后在切幕处重调 populateShrines
    std::vector<EventId> shrineList;
    // 整局只初始化一次、触发即永久移除（NoteForYourself 依赖跨局存档且原版 A15+ 禁用，不纳入）
    std::vector<EventId> specialOneTimeEventList;
    std::bitset<kMaxRelicNumId + 1> seenRelics;  // 本局已出现/已获取遗物位图（去重与跳过不再出）
    std::optional<RewardContext> rewardCtx = std::nullopt;
    std::optional<RewardContext> pendingEventReward = std::nullopt;
    std::optional<TreasureContext> treasureCtx = std::nullopt;
    std::optional<ShopContext> shopCtx = std::nullopt;
    std::optional<EventContext> eventCtx = std::nullopt;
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
    // 药水（紧凑列表：战斗中消耗后直接 erase 移除，获取统一走 RunActions::obtainPotion）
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
