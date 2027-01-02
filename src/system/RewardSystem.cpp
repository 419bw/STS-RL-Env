#include "src/system/RewardSystem.h"
#include "src/card/Cards.h"
#include "src/state/RunState.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace {

int applyPriceMult(int basePrice, float mult) {
    return static_cast<int>(std::round(basePrice * mult));
}

int rollCardPrice(CardRarity rarity, float mult, RngEngine& rng) {
    int lo = kEconomyConfig.shopCardCommonPriceMin;
    int hi = kEconomyConfig.shopCardCommonPriceMax;
    if (rarity == CardRarity::UNCOMMON) {
        lo = kEconomyConfig.shopCardUncommonPriceMin;
        hi = kEconomyConfig.shopCardUncommonPriceMax;
    } else if (rarity == CardRarity::RARE) {
        lo = kEconomyConfig.shopCardRarePriceMin;
        hi = kEconomyConfig.shopCardRarePriceMax;
    }
    return applyPriceMult(std::uniform_int_distribution<int>(lo, hi)(rng), mult);
}

int rollRelicPrice(RelicRarity rarity, float mult, RngEngine& rng) {
    int lo = kEconomyConfig.shopRelicCommonPriceMin;
    int hi = kEconomyConfig.shopRelicCommonPriceMax;
    if (rarity == RelicRarity::UNCOMMON) {
        lo = kEconomyConfig.shopRelicUncommonPriceMin;
        hi = kEconomyConfig.shopRelicUncommonPriceMax;
    } else if (rarity == RelicRarity::RARE) {
        lo = kEconomyConfig.shopRelicRarePriceMin;
        hi = kEconomyConfig.shopRelicRarePriceMax;
    }
    return applyPriceMult(std::uniform_int_distribution<int>(lo, hi)(rng), mult);
}

int getPotionPrice(PotionRarity rarity, float mult) {
    int base = kEconomyConfig.shopPotionCommonPrice;
    if (rarity == PotionRarity::UNCOMMON) {
        base = kEconomyConfig.shopPotionUncommonPrice;
    } else if (rarity == PotionRarity::RARE) {
        base = kEconomyConfig.shopPotionRarePrice;
    }
    return applyPriceMult(base, mult);
}

std::vector<CardId> collectShopCardPool(CardColor color, CardType type) {
    std::vector<CardId> ids;
    for (size_t i = 1; i <= kMaxCardNumId; ++i) {
        const CardDef& def = kCardDefs[i];
        if (def.valid && def.color == color && def.type == type &&
            (def.rarity == CardRarity::COMMON ||
             def.rarity == CardRarity::UNCOMMON ||
             def.rarity == CardRarity::RARE)) {
            ids.push_back(def.id);
        }
    }
    return ids;
}

std::vector<RelicId> collectUnownedRelics(const RunState& run,
                                          RelicRarity rarity,
                                          const std::vector<RelicId>& exclude) {
    std::vector<RelicId> ids;
    for (size_t i = 1; i <= kMaxRelicNumId; ++i) {
        const RelicDef& def = kRelicDefs[i];
        if (!def.valid || def.rarity != rarity) continue;
        if (run.seenRelics.test(i)) continue;
        if (std::find(exclude.begin(), exclude.end(), def.id) != exclude.end()) continue;
        ids.push_back(def.id);
    }
    return ids;
}

std::vector<PotionId> collectPotionPool(PotionRarity rarity) {
    std::vector<PotionId> ids;
    for (size_t i = 1; i <= kMaxPotionNumId; ++i) {
        const PotionDef& def = kPotionDefs[i];
        if (def.valid && def.rarity == rarity) {
            ids.push_back(def.id);
        }
    }
    return ids;
}

}  // namespace

namespace RewardSystem {

PotionId rollRandomPotion(RngEngine& rng) {
    const auto& econ = kEconomyConfig;
    int roll = std::uniform_int_distribution<int>(0, 99)(rng);
    PotionRarity tier = PotionRarity::RARE;
    if (roll < econ.potionCommonChance) {
        tier = PotionRarity::COMMON;
    } else if (roll < econ.potionCommonChance + econ.potionUncommonChance) {
        tier = PotionRarity::UNCOMMON;
    }
    auto pool = collectPotionPool(tier);
    if (pool.empty()) {
        for (PotionRarity fb : {PotionRarity::COMMON, PotionRarity::UNCOMMON, PotionRarity::RARE}) {
            pool = collectPotionPool(fb);
            if (!pool.empty()) break;
        }
    }
    if (pool.empty()) {
        return PotionId::NONE;
    }
    return pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng)];
}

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
    const auto& econ = kEconomyConfig;
    int goldMin = isElite ? econ.eliteGoldRewardMin : econ.normalGoldRewardMin;
    int goldMax = isElite ? econ.eliteGoldRewardMax : econ.normalGoldRewardMax;
    ctx.gold = std::uniform_int_distribution<int>(goldMin, goldMax)(run.rng.treasureRng);
    ctx.cardChoices = generateRewardCards(run, isElite);

    int potionRoll = std::uniform_int_distribution<int>(0, 99)(run.rng.potionRng);
    if (potionRoll < run.potionChance) {
        PotionId pid = rollRandomPotion(run.rng.potionRng);
        if (pid != PotionId::NONE) {
            ctx.potions.push_back({pid, false});
        }
        // 对齐原版 blizzardPotionMod：不钳制，白兽雕像等必掉场景允许降至负值
        run.potionChance -= econ.potionChanceStep;
    } else {
        run.potionChance += econ.potionChanceStep;
    }

    if (isElite) {
        ctx.relic = pickUnownedRelic(run, rollRelicTier(run.rng.relicRng), {}, run.rng.relicRng);
    }
    return ctx;
}

RelicRarity rollRelicTier(RngEngine& rng) {
    const auto& econ = kEconomyConfig;
    int relicRoll = std::uniform_int_distribution<int>(0, 99)(rng);
    if (relicRoll < econ.eliteRelicCommonChance) {
        return RelicRarity::COMMON;
    }
    if (relicRoll < econ.eliteRelicCommonChance + econ.eliteRelicUncommonChance) {
        return RelicRarity::UNCOMMON;
    }
    return RelicRarity::RARE;
}

RelicId pickUnownedRelic(RunState& run,
                         RelicRarity preferredRarity,
                         const std::vector<RelicId>& exclude,
                         RngEngine& rng) {
    auto pool = collectUnownedRelics(run, preferredRarity, exclude);
    if (pool.empty()) {
        for (RelicRarity fb : {RelicRarity::COMMON, RelicRarity::UNCOMMON, RelicRarity::RARE}) {
            pool = collectUnownedRelics(run, fb, exclude);
            if (!pool.empty()) break;
        }
    }
    if (pool.empty()) {
        return RelicId::NONE;
    }
    size_t idx = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng);
    RelicId picked = pool[idx];
    run.seenRelics.set(static_cast<size_t>(picked));
    return picked;
}

TreasureContext buildTreasure(RunState& run) {
    TreasureContext ctx;
    auto& rng = run.rng.treasureRng;
    const auto& econ = kEconomyConfig;
    int sizeRoll = std::uniform_int_distribution<int>(0, 99)(rng);
    int commonChance = econ.chestSmallCommonChance;
    int uncommonChance = econ.chestSmallUncommonChance;
    int goldChance = econ.chestSmallGoldChance;
    int baseGold = econ.chestSmallGoldBase;

    if (sizeRoll < econ.chestSmallChance) {
        ctx.chestSize = ChestSize::SMALL;
    } else if (sizeRoll < econ.chestSmallChance + econ.chestMediumChance) {
        ctx.chestSize = ChestSize::MEDIUM;
        commonChance = econ.chestMediumCommonChance;
        uncommonChance = econ.chestMediumUncommonChance;
        goldChance = econ.chestMediumGoldChance;
        baseGold = econ.chestMediumGoldBase;
    } else {
        ctx.chestSize = ChestSize::LARGE;
        commonChance = econ.chestLargeCommonChance;
        uncommonChance = econ.chestLargeUncommonChance;
        goldChance = econ.chestLargeGoldChance;
        baseGold = econ.chestLargeGoldBase;
    }

    int relicRoll = std::uniform_int_distribution<int>(0, 99)(rng);
    RelicRarity tier = RelicRarity::RARE;
    if (relicRoll < commonChance) {
        tier = RelicRarity::COMMON;
    } else if (relicRoll < commonChance + uncommonChance) {
        tier = RelicRarity::UNCOMMON;
    }
    ctx.relicTier = tier;

    if (std::uniform_int_distribution<int>(0, 99)(rng) < goldChance) {
        int lo = static_cast<int>(std::round(baseGold * (1.0f - econ.chestGoldVariance)));
        int hi = static_cast<int>(std::round(baseGold * (1.0f + econ.chestGoldVariance)));
        ctx.gold = std::uniform_int_distribution<int>(lo, hi)(rng);
    }
    return ctx;
}

ShopContext buildShop(RunState& run) {
    ShopContext ctx;
    auto& rng = run.rng.merchantRng;
    int asc = std::max(0, std::min(20, run.ascensionLevel));
    float priceMult = kAscensionTable[asc].shopPriceMult;
    CardColor color = getCharacterDef(run.characterId).color;

    // 5 张本职业卡：2 攻 / 2 技 / 1 能（类型池不足时回退到其他未选卡）
    const CardType slotTypes[] = {
        CardType::ATTACK, CardType::ATTACK,
        CardType::SKILL, CardType::SKILL,
        CardType::POWER
    };
    auto removePicked = [&](std::vector<CardId>& pool) {
        pool.erase(std::remove_if(pool.begin(), pool.end(), [&](CardId id) {
            return std::any_of(ctx.cards.begin(), ctx.cards.end(), [id](const ShopCardSlot& s) {
                return s.card && s.card->cardId == id;
            });
        }), pool.end());
    };

    for (CardType ct : slotTypes) {
        auto pool = collectShopCardPool(color, ct);
        removePicked(pool);
        if (pool.empty()) {
            for (CardType fb : {CardType::ATTACK, CardType::SKILL, CardType::POWER}) {
                pool = collectShopCardPool(color, fb);
                removePicked(pool);
                if (!pool.empty()) break;
            }
        }
        if (pool.empty()) break;
        size_t idx = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(rng);
        auto card = createCard(pool[idx]);
        int price = rollCardPrice(card->rarity, priceMult, rng);
        ctx.cards.push_back({std::move(card), price, false, false});
    }

    if (!ctx.cards.empty()) {
        size_t saleIdx = std::uniform_int_distribution<size_t>(0, ctx.cards.size() - 1)(rng);
        ctx.cards[saleIdx].onSale = true;
        ctx.cards[saleIdx].price = static_cast<int>(
            std::floor(ctx.cards[saleIdx].price * kEconomyConfig.shopSaleDiscount));
    }

    // 前 N-1 件按原版权重掷稀有度，最后 1 件为 SHOP 稀有度（池空时按常规稀有度回退）
    const auto& econ = kEconomyConfig;
    for (int i = 0; i < econ.shopRelicCount; ++i) {
        RelicRarity tier = RelicRarity::SHOP;
        if (i < econ.shopRelicCount - 1) {
            int roll = std::uniform_int_distribution<int>(0, 99)(rng);
            if (roll < econ.shopRelicCommonChance) {
                tier = RelicRarity::COMMON;
            } else if (roll < econ.shopRelicCommonChance + econ.shopRelicUncommonChance) {
                tier = RelicRarity::UNCOMMON;
            } else {
                tier = RelicRarity::RARE;
            }
        }
        RelicId rid = pickUnownedRelic(run, tier, {}, rng);
        if (rid == RelicId::NONE) break;
        int price = rollRelicPrice(getRelicDef(rid).rarity, priceMult, rng);
        ctx.relics.push_back({rid, price, false});
    }

    // 药水：对齐原版 ShopScreen.initPotions（65/25/10 稀有度权重 + ±5% 价格浮动）
    for (int i = 0; i < econ.shopPotionCount; ++i) {
        PotionId pid = rollRandomPotion(rng);
        if (pid == PotionId::NONE) break;
        int basePrice = getPotionPrice(getPotionDef(pid).rarity, 1.0f);
        float variance = std::uniform_real_distribution<float>(0.95f, 1.05f)(rng);
        int price = applyPriceMult(static_cast<int>(std::round(basePrice * variance)), priceMult);
        ctx.potions.push_back({pid, price, false});
    }

    ctx.cardRemovalPrice = applyPriceMult(run.cardRemovalCost, priceMult);
    ctx.cardRemovalAvailable = true;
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

CardId rollRandomCombatCard(RngEngine& rng,
                            CardColor color,
                            std::optional<CardType> type) {
    std::vector<CardId> pool;
    for (size_t i = 1; i <= kMaxCardNumId; ++i) {
        const CardDef& d = kCardDefs[i];
        if (!d.valid || d.color != color) continue;
        if (type && d.type != *type) continue;
        if (d.type == CardType::STATUS || d.type == CardType::CURSE) continue;
        if (d.rarity != CardRarity::COMMON
            && d.rarity != CardRarity::UNCOMMON
            && d.rarity != CardRarity::RARE) {
            continue;
        }
        if ((d.base.flags & CARD_FLAG_HEALING) != 0) continue;
        pool.push_back(d.id);
    }
    if (pool.empty()) return CardId::UNKNOWN;
    std::uniform_int_distribution<size_t> dist(0, pool.size() - 1);
    return pool[dist(rng)];
}

}  // namespace RewardSystem
