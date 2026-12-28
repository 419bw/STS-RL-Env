#include "src/flow/RunFlow.h"
#include "src/card/Cards.h"
#include "src/core/RandomManager.h"
#include "src/engine/GameEngine.h"
#include "src/map/MapGenerator.h"
#include "src/rules/BasicRules.h"
#include "src/state/RunState.h"
#include "src/system/EncounterSystem.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace {

const MapNode* findNode(const MapData& map, int x, int y) {
    if (y < 0 || y >= static_cast<int>(map.size())) return nullptr;
    for (const auto& node : map[y]) {
        if (node.x == x) return &node;
    }
    return nullptr;
}

bool isCardUpgradeable(const std::shared_ptr<AbstractCard>& card) {
    return card && !card->upgraded && card->type != CardType::STATUS && card->type != CardType::CURSE;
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

}  // namespace

void RunFlow::startNewRun(GameEngine& engine,
                          unsigned int seed,
                          int ascensionLevel,
                          CharacterId characterId) {
    engine.startNewRun(seed);
    combatFlow_.setPhase(BattlePhase::BATTLE_START);

    auto& run = *engine.runState;
    run.runSeed = seed;
    run.currentAct = 1;
    run.currentFloor = 0;
    run.ascensionLevel = std::max(0, std::min(20, ascensionLevel));
    run.characterId = characterId;
    run.phase = RunPhase::MAP;
    run.currentNodeType = NodeType::NONE;
    run.isVictory = false;
    run.lastCombatEarnedReward = false;
    run.rareCardOffset = kEconomyConfig.rareCardOffsetInit;
    run.potionChance = kEconomyConfig.potionChanceInit;
    run.rewardCtx.reset();
    run.deckSelectCtx.reset();
    run.currentMapX = -1;
    run.currentMapY = -1;

    const CharacterDef& cdef = getCharacterDef(characterId);
    run.player = std::make_shared<Player>(cdef.name, cdef.startingHp);
    run.gold = cdef.startingGold;
    run.masterDeck.clear();
    run.masterDeck.reserve(cdef.startingDeckSize);
    for (size_t i = 0; i < cdef.startingDeckSize; ++i) {
        run.masterDeck.push_back(createCard(cdef.startingDeck[i]));
    }

    BasicRules::registerRules(engine);

    MapGeneratorParams mapParams;
    mapParams.ascensionLevel = run.ascensionLevel;
    // MapGenerator 将 seed == 0 视作随机设备种子，规避以保证确定性复现
    unsigned int rawMapSeed = run.rng.mapRng();
    mapParams.seed = (rawMapSeed == 0) ? 1u : rawMapSeed;
    run.map = MapGenerator(mapParams).generate();

    EncounterSystem::generateActEncounters(run, run.currentAct);
}

std::vector<MapCoord> RunFlow::getReachableNodes(const RunState& runState) const {
    std::vector<MapCoord> out;
    if (runState.phase != RunPhase::MAP || runState.map.empty()) {
        return out;
    }

    int lastRow = static_cast<int>(runState.map.size()) - 1;
    if (runState.currentMapY < 0) {
        for (const auto& node : runState.map[0]) {
            if (!node.next_x.empty()) {
                out.push_back({node.x, 0});
            }
        }
        return out;
    }

    if (runState.currentMapY == lastRow) {
        out.push_back({0, kBossLayer});
        return out;
    }

    const MapNode* cur = findNode(runState.map, runState.currentMapX, runState.currentMapY);
    if (!cur) return out;

    for (int nx : cur->next_x) {
        bool dup = false;
        for (const auto& c : out) {
            if (c.x == nx) {
                dup = true;
                break;
            }
        }
        if (!dup && findNode(runState.map, nx, runState.currentMapY + 1)) {
            out.push_back({nx, runState.currentMapY + 1});
        }
    }
    return out;
}

bool RunFlow::enterNode(GameEngine& engine, int x, int y) {
    if (!engine.runState) return false;
    auto& run = *engine.runState;
    if (run.phase != RunPhase::MAP) return false;

    auto reachable = getReachableNodes(run);
    bool valid = std::any_of(reachable.begin(), reachable.end(), [x, y](const MapCoord& c) {
        return c.x == x && c.y == y;
    });
    if (!valid) return false;

    run.currentFloor += 1;
    run.currentMapX = x;
    run.currentMapY = y;

    NodeType type = NodeType::BOSS;
    if (y != kBossLayer) {
        const MapNode* node = findNode(run.map, x, y);
        if (!node) return false;
        type = node->type;
    }
    run.currentNodeType = type;

    EncounterId encId = EncounterId::UNKNOWN;
    switch (type) {
        case NodeType::MONSTER:
            encId = run.monsterList.at(run.monsterListIndex++);
            break;
        case NodeType::ELITE:
            encId = run.eliteList.at(run.eliteListIndex++);
            break;
        case NodeType::BOSS:
            encId = run.bossList.at(run.bossListIndex);
            break;
        case NodeType::REST:
            // 未来接入永恒羽毛等遗物时，在此发布 ON_REST_ENTER（回调只改数值不改 phase）
            run.phase = RunPhase::REST;
            return true;
        case NodeType::MERCHANT:
        case NodeType::TREASURE:
        case NodeType::UNKNOWN:
        case NodeType::NONE:
            // 商店/宝箱/事件房间暂未接入，直接回 MAP 推进主干
            run.phase = RunPhase::MAP;
            return true;
    }

    // 对齐原版 nextRoomTransition：每层用 runSeed + currentFloor 重置 5 路易失 RNG
    RandomManager floorRng(run.runSeed + static_cast<unsigned int>(run.currentFloor));
    auto monsters = EncounterSystem::spawnEncounter(encId, run.ascensionLevel, floorRng);
    engine.startCombat(std::move(monsters), std::move(floorRng));
    combatFlow_.setPhase(BattlePhase::BATTLE_START);
    run.phase = RunPhase::COMBAT;
    return true;
}

void RunFlow::gainGold(GameEngine& engine, int amount) {
    if (!engine.runState || amount <= 0) return;
    // 未来接入灵体外质/黄金神像时，在此通过查询拦截 amount
    engine.runState->gold += amount;
}

void RunFlow::addCardToMasterDeck(GameEngine& engine, std::shared_ptr<AbstractCard> card) {
    if (!engine.runState || !card) return;
    // 未来接入三蛋/陶瓷小鱼/御守/黑石护符时，在此统一拦截与广播 ON_CARD_OBTAINED
    engine.runState->masterDeck.push_back(std::move(card));
}

int RunFlow::loseHpOutOfCombat(GameEngine& engine, int amount) {
    if (!engine.runState || !engine.runState->player || amount <= 0) return 0;
    auto& run = *engine.runState;
    int actual = run.player->loseHp(amount);
    if (run.player->current_hp <= 0) {
        // 未来接入蜥蜴尾巴/瓶中精灵时，在此先判复活再置 RUN_OVER
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = false;
    }
    return actual;
}

bool RunFlow::claimGold(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD || !engine.runState->rewardCtx) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (ctx.goldClaimed || ctx.gold <= 0) return false;
    ctx.goldClaimed = true;
    gainGold(engine, ctx.gold);
    return true;
}

bool RunFlow::pickRewardCard(GameEngine& engine, int index) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD || !engine.runState->rewardCtx) {
        return false;
    }
    auto& ctx = *engine.runState->rewardCtx;
    if (ctx.cardClaimed) return false;
    if (index == -1) {
        ctx.cardClaimed = true;
        return true;
    }
    if (index < 0 || static_cast<size_t>(index) >= ctx.cardChoices.size()) {
        return false;
    }
    ctx.cardClaimed = true;
    addCardToMasterDeck(engine, std::move(ctx.cardChoices[static_cast<size_t>(index)]));
    return true;
}

bool RunFlow::leaveReward(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REWARD) {
        return false;
    }
    engine.runState->rewardCtx.reset();
    engine.runState->phase = RunPhase::MAP;
    return true;
}

std::vector<size_t> RunFlow::getUpgradeableDeckIndices(const RunState& runState) const {
    std::vector<size_t> indices;
    for (size_t i = 0; i < runState.masterDeck.size(); ++i) {
        if (isCardUpgradeable(runState.masterDeck[i])) {
            indices.push_back(i);
        }
    }
    return indices;
}

bool RunFlow::restHeal(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::REST || !engine.runState->player) {
        return false;
    }
    auto& run = *engine.runState;
    int healAmount = static_cast<int>(std::floor(run.player->max_hp * kEconomyConfig.restHealFraction));
    // 未来接入帝王枕头（+15）时，先经 RestHealQuery 修饰 healAmount，再走 player->heal（已含 HealAmountQuery）
    run.player->heal(healAmount);
    // 未来接入捕梦网/古茶具时，在此发布 ON_REST（只填 rewardCtx 或 counter，不改 phase）
    run.phase = run.rewardCtx.has_value() ? RunPhase::REWARD : RunPhase::MAP;
    return true;
}

bool RunFlow::restUpgradeCard(GameEngine& engine, size_t deckIndex) {
    if (!engine.runState || engine.runState->phase != RunPhase::REST) {
        return false;
    }
    auto& run = *engine.runState;
    if (deckIndex >= run.masterDeck.size() || !isCardUpgradeable(run.masterDeck[deckIndex])) {
        return false;
    }
    run.masterDeck[deckIndex]->upgrade();
    run.phase = RunPhase::MAP;
    return true;
}

bool RunFlow::openDeckSelect(GameEngine& engine,
                             DeckSelectPurpose purpose,
                             RunPhase returnPhase,
                             int minSelection,
                             int maxSelection) {
    if (!engine.runState || minSelection < 0 || maxSelection < minSelection || maxSelection == 0) {
        return false;
    }
    auto& run = *engine.runState;
    std::vector<size_t> candidates;
    if (purpose == DeckSelectPurpose::UPGRADE) {
        candidates = getUpgradeableDeckIndices(run);
    } else {
        candidates.reserve(run.masterDeck.size());
        for (size_t i = 0; i < run.masterDeck.size(); ++i) {
            if (run.masterDeck[i]) {
                candidates.push_back(i);
            }
        }
    }
    if (candidates.empty()) return false;

    int cap = static_cast<int>(candidates.size());
    DeckSelectContext ctx;
    ctx.purpose = purpose;
    ctx.returnPhase = returnPhase;
    ctx.candidateIndices = std::move(candidates);
    ctx.minSelection = std::min(minSelection, cap);
    ctx.maxSelection = std::min(maxSelection, cap);
    run.deckSelectCtx = std::move(ctx);
    run.phase = RunPhase::DECK_SELECT;
    return true;
}

bool RunFlow::completeDeckSelect(GameEngine& engine, const std::vector<int>& choiceIndices) {
    if (!engine.runState || engine.runState->phase != RunPhase::DECK_SELECT ||
        !engine.runState->deckSelectCtx) {
        return false;
    }
    auto& run = *engine.runState;
    const auto ctx = *run.deckSelectCtx;
    int count = static_cast<int>(choiceIndices.size());
    if (count < ctx.minSelection || count > ctx.maxSelection) {
        return false;
    }

    std::vector<size_t> deckIndices;
    deckIndices.reserve(choiceIndices.size());
    for (size_t i = 0; i < choiceIndices.size(); ++i) {
        int cIdx = choiceIndices[i];
        if (cIdx < 0 || static_cast<size_t>(cIdx) >= ctx.candidateIndices.size()) {
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if (choiceIndices[j] == cIdx) {
                return false;
            }
        }
        deckIndices.push_back(ctx.candidateIndices[static_cast<size_t>(cIdx)]);
    }

    // 倒序处理以免删除元素时导致前序索引偏移
    std::sort(deckIndices.rbegin(), deckIndices.rend());
    for (size_t idx : deckIndices) {
        auto& card = run.masterDeck[idx];
        switch (ctx.purpose) {
            case DeckSelectPurpose::UPGRADE:
                card->upgrade();
                break;
            case DeckSelectPurpose::REMOVE:
                run.masterDeck.erase(run.masterDeck.begin() + static_cast<std::ptrdiff_t>(idx));
                break;
            case DeckSelectPurpose::TRANSFORM: {
                CardId oldId = card->cardId;
                std::vector<CardId> pool;
                if (card->type == CardType::CURSE) {
                    pool = collectRewardPool(CardColor::CURSE, CardRarity::CURSE);
                } else {
                    CardColor color = getCharacterDef(run.characterId).color;
                    for (CardRarity r : {CardRarity::COMMON, CardRarity::UNCOMMON, CardRarity::RARE}) {
                        auto bucket = collectRewardPool(color, r);
                        pool.insert(pool.end(), bucket.begin(), bucket.end());
                    }
                }
                pool.erase(std::remove(pool.begin(), pool.end(), oldId), pool.end());
                if (!pool.empty()) {
                    size_t pick = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(run.rng.miscRng);
                    card = createCard(pool[pick]);
                }
                break;
            }
        }
    }

    run.deckSelectCtx.reset();
    run.phase = ctx.returnPhase;
    return true;
}

bool RunFlow::cancelDeckSelect(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::DECK_SELECT ||
        !engine.runState->deckSelectCtx) {
        return false;
    }
    auto& run = *engine.runState;
    if (run.deckSelectCtx->minSelection > 0) {
        return false;
    }
    RunPhase returnPhase = run.deckSelectCtx->returnPhase;
    run.deckSelectCtx.reset();
    run.phase = returnPhase;
    return true;
}

void RunFlow::finalizeCombat(GameEngine& engine) {
    // 触发一次 BattlePhase::BATTLE_END 分支，确保 PHASE_BATTLE_END 钩子在清理前运行
    combatFlow_.tick(engine);

    auto& run = *engine.runState;
    bool playerDead = engine.combatState->isPlayerDead;
    bool earnedReward = engine.combatState->hasKilledMonster;
    bool wasBoss = (run.currentMapY == kBossLayer);
    bool wasElite = (run.currentNodeType == NodeType::ELITE);

    run.lastCombatEarnedReward = (!playerDead && earnedReward);
    engine.endCombat();
    combatFlow_.setPhase(BattlePhase::BATTLE_START);

    if (playerDead) {
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = false;
    } else if (wasBoss) {
        run.phase = RunPhase::RUN_OVER;
        run.isVictory = true;
    } else if (earnedReward) {
        run.rewardCtx = buildCombatReward(run, wasElite);
        run.phase = RunPhase::REWARD;
    } else {
        // 小偷全逃：不发金币与卡牌奖励，直接回地图
        run.rewardCtx.reset();
        run.phase = RunPhase::MAP;
    }
}

void RunFlow::tick(GameEngine& engine) {
    if (!engine.runState || engine.runState->phase != RunPhase::COMBAT || !engine.combatState) {
        return;
    }

    if (combatFlow_.getCurrentPhase() == BattlePhase::BATTLE_END) {
        finalizeCombat(engine);
        return;
    }

    combatFlow_.tick(engine);

    if (combatFlow_.getCurrentPhase() == BattlePhase::BATTLE_END) {
        finalizeCombat(engine);
    }
}
