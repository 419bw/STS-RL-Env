#pragma once

#include <memory>
#include <vector>
#include "src/core/Types.h"
#include "src/generated/CardData.gen.h"

class AbstractCard;
class RunState;
struct RewardContext;

namespace RewardSystem {

// 收集指定颜色与稀有度的卡牌 ID 池
std::vector<CardId> collectRewardPool(CardColor color, CardRarity rarity);

// 按原版概率 + rareCardOffset 保底抽稀有度并推进偏移
CardRarity rollCardRarity(RunState& run, bool isElite);

// 生成去重战斗奖励卡牌（稀有度池不足时按低稀有度优先回退）
std::vector<std::shared_ptr<AbstractCard>> generateRewardCards(RunState& run, bool isElite);

// 构建战斗胜利奖励（金币 + 卡牌；未来挂接药水与精英遗物）
RewardContext buildCombatReward(RunState& run, bool isElite);

// 变化卡牌：排除原卡 ID（诅咒变诅咒，其他变同色非基础卡），走 rng.miscRng
std::shared_ptr<AbstractCard> pickTransformCard(RunState& run, const AbstractCard& original);

}  // namespace RewardSystem
