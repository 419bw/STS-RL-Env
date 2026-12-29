#include "CombatActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include "src/core/Queries.h"
#include "src/utils/Logger.h"
#include <random>
#include <vector>

bool ClearBlockAction::update(GameEngine&) {
    if (!target->isDead()) {
        BlockDecayQuery query{target.get(), target->block, 0};
        target->processQuery(query);
        target->block = query.nextBlock;
    }
    return true;
}

bool RechargeEnergyAction::update(GameEngine&) {
    if (!player->isDead()) {
        EnergyRechargeQuery query{player.get(), player->getEnergy(), player->getMaxEnergy(), player->getMaxEnergy()};
        player->processQuery(query);
        player->resetEnergy(query.nextEnergy);
    }
    return true;
}

bool GainEnergyAction::update(GameEngine&) {
    if (!player->isDead()) {
        player->gainEnergy(amount);
    }
    return true;
}

bool HealAction::update(GameEngine& engine) {
    if (!target->isDead()) {
        int healed = target->heal(amount);
        STS_LOG(*engine.combatState, target->name << " 回复了 " << healed
                << " 点生命值，当前血量: " << target->current_hp << "\n");
    }
    return true;
}

DamageAction::DamageAction(std::shared_ptr<Character> src, std::shared_ptr<Character> tgt, int a,
                           DamageType type, std::shared_ptr<int> hpLostAccum)
    : source(src), target(tgt), amount(a), damageType(type), outHpLost(std::move(hpLostAccum)) {}

bool DamageAction::update(GameEngine& engine) {
    if (!target->isDead()) {
        int final_damage = target->calculateFinalDamage(amount, source.get(), damageType);

        // 第一层广播：ON_ATTACKED 在扣甲前发布，携带破甲前伤害
        if (this->damageType == DamageType::ATTACK) {
            DamageContext ctx(target.get(), source.get(), this->damageType, final_damage);
            engine.eventBus.publish(EventType::ON_ATTACKED, engine, &ctx);
        }

        int prevBlock = target->block;
        Character::DamageResult receipt = target->takeDamage(final_damage, damageType);
        if (prevBlock > 0 && target->block == 0) {
            engine.eventBus.publish(EventType::ON_BLOCK_BROKEN, engine, target.get());
        }

        if (receipt.damage_taken > 0 || receipt.hp_lost > 0) {
            STS_LOG(*engine.combatState, target->name << " 受到了 " << final_damage
                      << " 点伤害，破甲 " << receipt.damage_taken
                      << "，真实掉血 " << receipt.hp_lost
                      << "，剩余血量: " << target->current_hp
                      << ", 剩余格挡: " << target->block << "\n");
        } else {
            STS_LOG(*engine.combatState, target->name << " 受到了 " << final_damage
                      << " 点伤害，完全被格挡！剩余格挡: " << target->block << "\n");
        }

        // 第二层广播：ON_UNBLOCKED_DAMAGE_TAKEN 在扣甲扣血后发布，携带破甲后伤害
        if (receipt.damage_taken > 0) {
            DamageContext ctx(target.get(), source.get(), this->damageType, receipt.damage_taken);
            engine.eventBus.publish(EventType::ON_UNBLOCKED_DAMAGE_TAKEN, engine, &ctx);
        }

        // 第三层广播：ON_HP_LOST 仅在实际掉血后发布
        if (receipt.hp_lost > 0) {
            if (target == engine.combatState->player) {
                ++engine.combatState->playerHpLossCount;
            }
            if (outHpLost) *outHpLost += receipt.hp_lost;
            DamageContext ctx(target.get(), source.get(), this->damageType, receipt.hp_lost);
            engine.eventBus.publish(EventType::ON_HP_LOST, engine, &ctx);
        }
    }
    return true;
}

RandomDamageAction::RandomDamageAction(std::shared_ptr<Character> src, int dmg,
                                       DamageType type)
    : source(src), damage(dmg), damageType(type) {}

bool RandomDamageAction::update(GameEngine& engine) {
    if (!source || source->isDead()) {
        return true;
    }

    std::vector<std::shared_ptr<Monster>> alive;
    for (auto& m : engine.combatState->monsters) {
        if (!m->isDead()) {
            alive.push_back(m);
        }
    }

    if (alive.empty()) {
        return true;
    }

    std::uniform_int_distribution<size_t> dist(0, alive.size() - 1);
    auto target = alive[dist(engine.combatState->combatRng.cardRandomRng)];

    engine.actionManager.addActionToFront(std::make_unique<DamageAction>(
        source, target, damage, damageType));

    return true;
}

LoseHpAction::LoseHpAction(std::shared_ptr<Character> t, int a, std::shared_ptr<Character> src)
    : target(t), amount(a), source(std::move(src)) {}

bool LoseHpAction::update(GameEngine& engine) {
    if (!target->isDead()) {
        int actual_hp_lost = target->loseHp(amount);

        if (actual_hp_lost > 0) {
            if (target == engine.combatState->player) {
                ++engine.combatState->playerHpLossCount;
            }
            STS_LOG(*engine.combatState, target->name << " 失去了 " << actual_hp_lost
                      << " 点生命值（无视护甲），剩余血量: " << target->current_hp << "\n");
            DamageContext ctx(target.get(), source.get(), DamageType::HP_LOSS, actual_hp_lost);
            engine.eventBus.publish(EventType::ON_HP_LOST, engine, &ctx);
        }
    }
    return true;
}

GainBlockAction::GainBlockAction(std::shared_ptr<Character> t, int a)
    : target(t), amount(a) {}

std::unique_ptr<GainBlockAction> GainBlockAction::fromCard(std::shared_ptr<Character> t, int baseBlock) {
    int finalBlock = t->calculateFinalBlock(baseBlock);
    return std::make_unique<GainBlockAction>(std::move(t), finalBlock);
}

bool GainBlockAction::update(GameEngine& engine) {
    if (!target->isDead()) {
        int gained = target->addBlockFinal(amount);

        STS_LOG(*engine.combatState, target->name << " 获得了 " << gained
                  << " 点格挡，当前格挡: " << target->block << "\n");

        if (gained > 0) {
            engine.eventBus.publish(EventType::ON_BLOCK_GAINED, engine, target.get());
        }
    }
    return true;
}

GainBlockRandomMonsterAction::GainBlockRandomMonsterAction(std::shared_ptr<Character> src, int amt)
    : source(std::move(src)), amount(amt) {}

bool GainBlockRandomMonsterAction::update(GameEngine& engine) {
    auto& combat = *engine.combatState;
    std::vector<std::shared_ptr<Monster>> candidates;
    for (const auto& m : combat.monsters) {
        if (m != source && !m->isDead()) {
            candidates.push_back(m);
        }
    }
    std::shared_ptr<Character> target;
    if (!candidates.empty()) {
        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        target = candidates[dist(combat.combatRng.aiRng)];
    } else {
        target = source;
    }
    if (target && !target->isDead()) {
        int gained = target->addBlockFinal(amount);
        STS_LOG(combat, target->name << " 获得了 " << gained
                  << " 点格挡，当前格挡: " << target->block << "\n");
        if (gained > 0) {
            engine.eventBus.publish(EventType::ON_BLOCK_GAINED, engine, target.get());
        }
    }
    return true;
}
