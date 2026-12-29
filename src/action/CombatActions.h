#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include "src/core/Types.h"
#include <memory>

// 回合开始格挡衰减（走 BlockDecayQuery，支持壁垒/残影/卡尺）
class ClearBlockAction : public AbstractAction {
    std::shared_ptr<Character> target;
public:
    explicit ClearBlockAction(std::shared_ptr<Character> t) : target(std::move(t)) {}
    bool update(GameEngine& engine) override;
};

// 回合开始能量恢复（走 EnergyRechargeQuery，支持最大能量/冰淇淋）
class RechargeEnergyAction : public AbstractAction {
    std::shared_ptr<Player> player;
public:
    explicit RechargeEnergyAction(std::shared_ptr<Player> p) : player(std::move(p)) {}
    bool update(GameEngine& engine) override;
};

class GainEnergyAction : public AbstractAction {
    std::shared_ptr<Player> player;
    int amount;
public:
    GainEnergyAction(std::shared_ptr<Player> p, int amt) : player(std::move(p)), amount(amt) {}
    bool update(GameEngine& engine) override;
};

class HealAction : public AbstractAction {
    std::shared_ptr<Character> target;
    int amount;
public:
    HealAction(std::shared_ptr<Character> t, int amt) : target(std::move(t)), amount(amt) {}
    bool update(GameEngine& engine) override;
};

class DamageAction : public AbstractAction {
    std::shared_ptr<Character> source;
    std::shared_ptr<Character> target;
    int amount;
    DamageType damageType;
    std::shared_ptr<int> outHpLost;
public:
    DamageAction(std::shared_ptr<Character> src, std::shared_ptr<Character> tgt, int a,
                 DamageType type = DamageType::ATTACK,
                 std::shared_ptr<int> hpLostAccum = nullptr);
    bool update(GameEngine& engine) override;
};

class RandomDamageAction : public AbstractAction {
    std::shared_ptr<Character> source;
    int damage;
    DamageType damageType;
public:
    RandomDamageAction(std::shared_ptr<Character> src, int dmg,
                       DamageType type = DamageType::ATTACK);
    bool update(GameEngine& engine) override;
};

class LoseHpAction : public AbstractAction {
    std::shared_ptr<Character> target;
    int amount;
    std::shared_ptr<Character> source;
public:
    LoseHpAction(std::shared_ptr<Character> t, int a, std::shared_ptr<Character> src = nullptr);
    bool update(GameEngine& engine) override;
};

// 纯裸格挡（对齐原版 GainBlockAction）：不吃敏捷/脆弱；卡牌格挡统一使用 fromCard()
class GainBlockAction : public AbstractAction {
    std::shared_ptr<Character> target;
    int amount;
public:
    GainBlockAction(std::shared_ptr<Character> t, int a);
    // 在入队时快照 calculateFinalBlock(baseBlock)，对齐原版 applyPowersToBlock()
    static std::unique_ptr<GainBlockAction> fromCard(std::shared_ptr<Character> t, int baseBlock);
    bool update(GameEngine& engine) override;
};

class GainBlockRandomMonsterAction : public AbstractAction {
    std::shared_ptr<Character> source;
    int amount;
public:
    GainBlockRandomMonsterAction(std::shared_ptr<Character> src, int amt);
    bool update(GameEngine& engine) override;
};
