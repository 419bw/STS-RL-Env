#pragma once

#include <cstddef>
#include <memory>
#include <vector>
#include "src/state/RunState.h"

class AbstractCard;
class AbstractPotion;
class AbstractRelic;
class GameEngine;

// ==========================================
// RunActions - 局外外部动作入口（对称 PlayerActions）
//
// 所有局外操作均同步写回 RunState，不走战斗内 ActionManager 队列。
// 除 RunFlow::startNewRun 初始化外，局外业务代码一律通过此类修改 RunState/player 状态。
// ==========================================
class RunActions {
public:
    // --- 统一局外状态写入口（供奖励/篝火/商店/事件共用，便于遗物单点拦截） ---
    static void gainGold(GameEngine& engine, int amount);
    static bool spendGold(GameEngine& engine, int amount);  // 商店消费（余额不足不扣款；未来 Maw Bank 仅拦截此入口）
    static int loseGold(GameEngine& engine, int amount);    // 事件丢钱/付费（不触发商店消费语义）
    static void addCardToMasterDeck(GameEngine& engine, std::shared_ptr<AbstractCard> card);
    static void removeCardFromMasterDeck(GameEngine& engine, size_t deckIndex);
    static bool upgradeCardInMasterDeck(GameEngine& engine, size_t deckIndex);
    static int getMaxPotionSlots(const RunState& runState);
    static bool obtainPotion(GameEngine& engine, std::shared_ptr<AbstractPotion> potion);
    static bool usePotionOutOfCombat(GameEngine& engine, size_t index);
    static bool discardPotion(GameEngine& engine, size_t index);
    static int healOutOfCombat(GameEngine& engine, int amount);
    static int loseHpOutOfCombat(GameEngine& engine, int amount);
    static void increaseMaxHp(GameEngine& engine, int amount);
    static void decreaseMaxHp(GameEngine& engine, int amount);
    static bool grantRelic(GameEngine& engine, std::shared_ptr<AbstractRelic> relic);
    static void clearTransientContexts(RunState& run);

    // --- REWARD 阶段操作 ---
    static bool claimGold(GameEngine& engine);
    static bool claimRelic(GameEngine& engine);
    static bool claimPotion(GameEngine& engine, size_t index = 0);
    static bool pickRewardCard(GameEngine& engine, int index);  // -1 表示跳过
    static bool leaveReward(GameEngine& engine);

    // --- TREASURE（宝箱房）阶段操作 ---
    static bool openChest(GameEngine& engine);
    static bool leaveTreasure(GameEngine& engine);

    // --- SHOP（商店）阶段操作 ---
    static bool buyShopCard(GameEngine& engine, size_t index);
    static bool buyShopRelic(GameEngine& engine, size_t index);
    static bool buyShopPotion(GameEngine& engine, size_t index);
    static bool buyShopCardRemoval(GameEngine& engine);
    static bool leaveShop(GameEngine& engine);

    // --- REST（篝火）阶段操作（未来铲子/烟斗/壶铃等新选项走 RestOptionsQuery） ---
    static std::vector<size_t> getUpgradeableDeckIndices(const RunState& runState);
    static bool restHeal(GameEngine& engine);
    static bool restUpgradeCard(GameEngine& engine, size_t deckIndex);

    // --- DECK_SELECT 局外卡组选牌（升级/删牌/变化，结束后回到 returnPhase） ---
    static bool openDeckSelect(GameEngine& engine,
                               DeckSelectPurpose purpose,
                               RunPhase returnPhase,
                               int minSelection = 1,
                               int maxSelection = 1);
    static bool completeDeckSelect(GameEngine& engine, const std::vector<int>& choiceIndices);
    static bool cancelDeckSelect(GameEngine& engine);
};
