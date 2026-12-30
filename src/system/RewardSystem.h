#pragma once

#include <memory>
#include <optional>
#include <vector>
#include "src/core/RandomManager.h"
#include "src/core/Types.h"
#include "src/generated/CardData.gen.h"
#include "src/generated/RelicData.gen.h"

class AbstractCard;
class RunState;
struct RewardContext;
struct ShopContext;
struct TreasureContext;

namespace RewardSystem {

// 收集指定颜色与稀有度的卡牌 ID 池
std::vector<CardId> collectRewardPool(CardColor color, CardRarity rarity);

// 按原版概率 + rareCardOffset 保底抽稀有度并推进偏移
CardRarity rollCardRarity(RunState& run, bool isElite);

// 生成去重战斗奖励卡牌（稀有度池不足时按低稀有度优先回退）
std::vector<std::shared_ptr<AbstractCard>> generateRewardCards(RunState& run, bool isElite);

// 构建战斗胜利奖励（金币 + 卡牌；未来挂接药水与精英遗物）
RewardContext buildCombatReward(RunState& run, bool isElite);

// 按稀有度从玩家尚未拥有的遗物中随机抽取（池空时回退到其他稀有度）
RelicId pickUnownedRelic(const RunState& run,
                         RelicRarity preferredRarity,
                         const std::vector<RelicId>& exclude,
                         RngEngine& rng);

// 构建宝箱房内容（原版小/中/大箱概率与金币区间，走 rng.treasureRng）
TreasureContext buildTreasure(RunState& run);

// 构建商店商品与价格（读 economy.json 与 Asc16 shopPriceMult，走 rng.merchantRng）
ShopContext buildShop(RunState& run);

// 变化卡牌：排除原卡 ID（诅咒变诅咒，其他变同色非基础卡），走 rng.miscRng
std::shared_ptr<AbstractCard> pickTransformCard(RunState& run, const AbstractCard& original);

// 战斗内随机生成卡牌（仅 COMMON/UNCOMMON/RARE 且排除 CARD_FLAG_HEALING）
CardId rollRandomCombatCard(RngEngine& rng,
                            CardColor color,
                            std::optional<CardType> type = std::nullopt);

}  // namespace RewardSystem
