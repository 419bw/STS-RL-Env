#include "src/system/RewardSystem.h"
#include "src/card/Cards.h"
#include "src/state/RunState.h"
#include <algorithm>
#include <random>

namespace RewardSystem {

std::vector<CardId> collectRewardPool(CardColor color, CardRarity rarity) {
    std::vector<CardId> ids;
    for (size_t i = 1; i <= kMaxCardNumId; ++i) {
        const CardDef& def = kCardDefs[i];
        if (def.valid && def.color == color && def.rarity == rarity) {
            ids.push_back(def.id);
        }
    }
    return ids;
}

CardRarity rollCardRarity(RunState& run, bool isElite) {
    int baseRare = isElite ? kEconomyConfig.eliteRareChance : kEconomyConfig.normalRareChance;
    int baseUncommon = isElite ? kEconomyConfig.eliteUncommonChance : kEconomyConfig.normalUncommonChance;
    int roll = std::uniform_int_distribution<int>(0, 99)(run.rng.cardRng);

    int rareCutoff = baseRare + run.rareCardOffset;
    if (roll < rareCutoff) {
        run.rareCardOffset = kEconomyConfig.rareCardOffsetInit;
        return CardRarity::RARE;
    }
    if (roll < rareCutoff + baseUncommon) {
        return CardRarity::UNCOMMON;
    }
    run.rareCardOffset = std::min(kEconomyConfig.rareCardOffsetMax, run.rareCardOffset + 1);
    return CardRarity::COMMON;
}

std::vector<std::shared_ptr<AbstractCard>> generateRewardCards(RunState& run, bool isElite) {
    CardColor color = getCharacterDef(run.characterId).color;
    // 未来支持 Question Card / Busted Crown 时通过查询调整此数量
    std::vector<std::shared_ptr<AbstractCard>> choices;
    choices.reserve(static_cast<size_t>(kEconomyConfig.rewardCardCount));

    auto removePicked = [&](std::vector<CardId>& pool) {
        pool.erase(std::remove_if(pool.begin(), pool.end(), [&](CardId id) {
            return std::any_of(choices.begin(), choices.end(), [id](const auto& c) {
                return c->cardId == id;
            });
        }), pool.end());
    };

    for (int slot = 0; slot < kEconomyConfig.rewardCardCount; ++slot) {
        CardRarity rolled = rollCardRarity(run, isElite);
        auto pool = collectRewardPool(color, rolled);
        removePicked(pool);

        // 若该稀有度已无未选候选（如 Uncommon/Rare 暂未填满），按低稀有度优先回退
        if (pool.empty()) {
            for (CardRarity fb : {CardRarity::COMMON, CardRarity::UNCOMMON, CardRarity::RARE}) {
                pool = collectRewardPool(color, fb);
                removePicked(pool);
                if (!pool.empty()) break;
            }
        }

        if (pool.empty()) break;

        size_t idx = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(run.rng.cardRng);
        choices.push_back(createCard(pool[idx]));
    }
    return choices;
}

RewardContext buildCombatReward(RunState& run, bool isElite) {
    RewardContext ctx;
    int goldMin = isElite ? kEconomyConfig.eliteGoldRewardMin : kEconomyConfig.normalGoldRewardMin;
    int goldMax = isElite ? kEconomyConfig.eliteGoldRewardMax : kEconomyConfig.normalGoldRewardMax;
    ctx.gold = std::uniform_int_distribution<int>(goldMin, goldMax)(run.rng.treasureRng);
    ctx.cardChoices = generateRewardCards(run, isElite);
    // 未来在此挂接药水掉落（消耗 run.potionChance / rng.potionRng）与精英遗物掉落
    return ctx;
}

std::shared_ptr<AbstractCard> pickTransformCard(RunState& run, const AbstractCard& original) {
    std::vector<CardId> pool;
    if (original.type == CardType::CURSE) {
        pool = collectRewardPool(CardColor::CURSE, CardRarity::CURSE);
    } else {
        CardColor color = getCharacterDef(run.characterId).color;
        for (CardRarity r : {CardRarity::COMMON, CardRarity::UNCOMMON, CardRarity::RARE}) {
            auto bucket = collectRewardPool(color, r);
            pool.insert(pool.end(), bucket.begin(), bucket.end());
        }
    }
    pool.erase(std::remove(pool.begin(), pool.end(), original.cardId), pool.end());
    if (pool.empty()) {
        return nullptr;
    }
    size_t pick = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(run.rng.miscRng);
    return createCard(pool[pick]);
}

}  // namespace RewardSystem
