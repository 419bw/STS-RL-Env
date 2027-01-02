#pragma once

#include <memory>
#include <vector>
#include <cstdint>

// ==========================================
// 核心枚举类型 (Enums)
// ==========================================

// 卡牌类型
enum class CardType {
    ATTACK,   // 攻击牌
    SKILL,    // 技能牌
    POWER,    // 能力牌
    STATUS,   // 状态牌
    CURSE     // 诅咒牌
};

enum class CardColor : uint8_t {
    RED = 0,        // 铁甲战士
    GREEN = 1,      // 静默猎手
    BLUE = 2,       // 故障机器人
    PURPLE = 3,     // 观者
    COLORLESS = 4,  // 无色（含状态牌）
    CURSE = 5       // 诅咒
};

enum class ContentPool : uint8_t {
    SHARED = 0,
    RED = 1,
    GREEN = 2,
    BLUE = 3,
    PURPLE = 4
};

enum class CardRarity : uint8_t {
    BASIC = 0,
    COMMON = 1,
    UNCOMMON = 2,
    RARE = 3,
    SPECIAL = 4,
    CURSE = 5
};

enum class RelicRarity : uint8_t {
    STARTER = 0,
    COMMON = 1,
    UNCOMMON = 2,
    RARE = 3,
    SHOP = 4,
    BOSS = 5,
    EVENT = 6
};

enum class PotionRarity : uint8_t {
    COMMON = 0,
    UNCOMMON = 1,
    RARE = 2
};

// 卡牌目标类型
enum class CardTarget {
    ENEMY,          // 单体敌人
    ALL_ENEMY,      // 全体敌人
    SELF,           // 自身
    NONE,           // 无目标
    RANDOM          // 随机敌人
};

// 药水目标类型
enum class PotionTarget {
    ENEMY,          // 单体敌人
    ALL_ENEMY,      // 全体敌人
    SELF,           // 自身
    NONE            // 无目标
};

// 战斗状态枚举：战斗流程的生命周期
enum class BattlePhase {
    BATTLE_START,        // 战斗开始 (洗牌、触发初始遗物)

    ROUND_START,         // 轮次开始 (所有角色回到起始状态)

    PLAYER_TURN_START,   // 玩家回合开始 (重置费用、触发回合开始遗物、抽牌)
    PLAYER_ACTION,       // 玩家行动阶段 (引擎挂起，等待 AI/玩家 输入)
    PLAYER_TURN_END,     // 玩家回合结束 (触发手牌清空、弃牌)

    MONSTER_TURN_START,  // 怪物回合开始 (如果有多个怪物，这里会循环)
    MONSTER_TURN,        // 怪物行动阶段 (怪物执行意图)
    MONSTER_TURN_END,    // 怪物回合结束

    ROUND_END,           // 轮次结束 (所有怪物行动完毕，触发各种Debuff掉层、中毒结算等)

    BATTLE_END           // 战斗结束 (胜利或失败)
};

// 事件类型
enum class EventType {
    // 宏观阶段事件 (由 CombatFlow 状态机发布)
    PHASE_BATTLE_START,
    PHASE_ROUND_START,
    PHASE_PLAYER_TURN_START,
    PHASE_PLAYER_ACTION,
    PHASE_PLAYER_TURN_END,
    PHASE_MONSTER_TURN_START,
    PHASE_MONSTER_TURN,
    PHASE_MONSTER_TURN_END,
    PHASE_ROUND_END,
    PHASE_BATTLE_END,

    // 微观触发事件 (由具体动作/状态发布)
    ON_CARD_PLAYING,      // 准备打出牌时
    ON_CARD_PLAYED,       // 打出牌后
    ON_ATTACK,            // 攻击时
    ON_ATTACKED,          // 被攻击时（肢体接触，不管有没有格挡，唤醒荆棘、火焰屏障）
    ON_UNBLOCKED_DAMAGE_TAKEN,  // 护甲击穿时（唤醒静电释放、多层护甲）
    ON_HP_LOST,           // 失去生命值时（肉体流血，唤醒撕裂、红骷髅）
    ON_TURN_START,        // 角色回合开始时 (带参：是谁的回合)
    ON_TURN_END,          // 角色回合结束时 (带参：是谁的回合)
    ON_ROUND_END,         // 整个轮次结束时 (所有带层数的状态统一在这里结算)

    // 牌库流转事件 (由 DeckSystem 发布)
    ON_SHUFFLE,           // 洗牌时
    ON_CARD_DRAWN,        // 抽牌时
    ON_CARD_DISCARDED,    // 卡牌进入弃牌堆时
    ON_CARD_EXHAUSTED,     // 卡牌进入消耗堆时

    // 药水事件 (由 PlayerActions 发布)
    ON_POTION_USED,       // 药水被使用时

    // 扩展战斗事件
    ON_MONSTER_DEATH,     // 怪物死亡（在 clearPowers 之前发布）
    ON_BLOCK_GAINED,      // 获得格挡后（如势不可挡）
    ON_BLOCK_BROKEN,      // 格挡被击破（如手钻）
    ON_POWER_APPLIED,     // 状态施加成功后（如冠军腰带）

    EVENT_TYPE_COUNT
};

// 状态效果类型
enum class PowerType {
    BUFF,    // 增益
    DEBUFF   // 减益
};

// 伤害类型
enum class DamageType {
    ATTACK,     // 攻击伤害（攻击牌、怪物攻击，受力量/虚弱/易伤影响）
    THORNS,     // 荆棘伤害（不受力量/虚弱影响，但受护甲影响）
    HP_LOSS     // 直接掉血（中毒、献祭等，无视护甲，只走最终阶段）
};

// 前向声明
class Character;

// 伤害信息结构体（事件广播用的快递盒）
struct DamageInfo {
    Character* source;      // 肇事者
    DamageType type;        // 伤害类型
    int amount;             // 具体数值

    DamageInfo() : source(nullptr), type(DamageType::ATTACK), amount(0) {}
    DamageInfo(Character* src, DamageType t, int a) : source(src), type(t), amount(a) {}
};

// 伤害事件上下文（EventBus 发布时用的完整上下文）
struct DamageContext {
    Character* target;      // 受害者
    DamageInfo info;        // 伤害信息

    DamageContext() : target(nullptr) {}
    DamageContext(Character* tgt, DamageInfo i) : target(tgt), info(i) {}
    DamageContext(Character* tgt, Character* src, DamageType t, int a)
        : target(tgt), info(src, t, a) {}
};

enum class CardAfterPlay {
    NORMAL,   // 能力牌消失 / 消耗牌进消耗堆 / 其余进弃牌堆
    EXHAUST,  // 强制进消耗堆（能力牌生效后仍消失，不触发消耗）
    PURGE     // 仅从 limbo 移除销毁（不进弃/消耗堆，不发 ON_CARD_EXHAUSTED）
};

struct CardPlayedContext {
    class AbstractCard* card;
    std::shared_ptr<Character> target;
    CardAfterPlay afterPlay;
    int rawEnergyOnUse;  // 捕获于 ON_CARD_PLAYING 之前，防止重放叠加 X 药等修改
    int replayCount;     // 由双发/回响/复制药水等累加，在本牌收尾后统一克隆重放
};

struct PowerContext {
    Character* source;
    Character* target;
    class AbstractPower* power;
};

// ==========================================
// 玩家行动子状态 (State Phase)
// 用于细化 PLAYER_ACTION 阶段
// ==========================================

enum class StatePhase {
    BATTLE_START,                 // 战斗开始阶段
    ROUND_START,                  // 轮次开始阶段
    PLAYER_TURN_START,            // 玩家回合开始阶段
    PLAYING_CARD,                 // 自由出牌阶段
    PLAYER_TURN_END,              // 玩家回合结束阶段
    WAITING_FOR_CARD_SELECTION,   // 队列挂起，等待选牌阶段
    MONSTER_TURN_START,           // 怪物回合开始阶段
    MONSTER_TURN,                 // 怪物行动阶段
    MONSTER_TURN_END,             // 怪物回合结束阶段
    ROUND_END,                    // 轮次结束阶段
    BATTLE_END                    // 战斗结束阶段
};

// ==========================================
// 选牌目的枚举 (Selection Purpose)
// 用于路由选牌后的物理结算动作
// ==========================================

enum class SelectionPurpose {
    EXHAUST_FROM_HAND,      // 从手牌选一张消耗 (如: 坚毅)
    MOVE_TO_HAND,           // 选一张放入手牌 (如: 全息影像、寻求)
    DISCARD_FROM_HAND,      // 从手牌选一张丢弃 (如: 绝境求生)
    UPGRADE_IN_HAND,        // 选一张手牌升级 (如: 武装)
    PUT_ON_TOP_OF_DRAW,         // 选一张放到抽牌堆顶 (如: 头槌、战吼)
    DUPLICATE_TO_HAND,          // 选一张复制进手牌 (如: 双持)
    PUT_ON_BOTTOM_OF_DRAW_FREE, // 选牌放抽牌堆底并设 freeToPlayOnce (如: 预谋)
    ADD_DISCOVERY_TO_HAND,      // 3 选 1 临时牌进手牌并本回合 0 费 (如: 发现、攻击/技能/能力/无色药水)
    DISCARD_AND_DRAW,           // 弃任意张手牌并抽等量牌 (如: 赌徒特酿)
    MOVE_TO_HAND_FREE           // 选牌移入手牌并本回合 0 费 (如: 液态记忆)
};

// ==========================================
// 牌堆类型枚举 (Pile Type)
// 用于 RequestCardSelectionAction 实时获取牌堆
// 解决时序问题：创建时只记录类型，执行时获取最新状态
// ==========================================

enum class PileType {
    HAND,           // 手牌
    DRAW_PILE,      // 抽牌堆
    DISCARD_PILE,   // 弃牌堆
    EXHAUST_PILE,   // 消耗堆
    LIMBO           // 滞留区
};

// ==========================================
// 选牌上下文结构体 (Card Selection Context)
//
// 封装所有选牌相关状态，使用 optional 管理
// 专供 RL 环境的 Observation 读取
//
// 区间控制示例：
// - "必须选1张" -> minSelection=1, maxSelection=1
// - "最多选2张" -> minSelection=0, maxSelection=2
// ==========================================
struct CardSelectionContext {
    std::vector<std::shared_ptr<class AbstractCard>> choices;  // 供 AI 选择的牌库快照
    SelectionPurpose purpose;                                  // 选完之后用来干嘛
    int minSelection = 1;                                      // 最少选几张
    int maxSelection = 1;                                      // 最多选几张
    int param = 0;                                             // 附带参数（如双持复制份数）
};
