#pragma once

#include "AbstractPower.h"
#include "src/core/ForwardDeclarations.h"

// ==========================================
// 具体状态：易伤 (Vulnerable) - 数值修饰型
// 
// 特性：
// - 受到伤害增加 50%（默认）
// - 轮次结束时层数 -1
// - 刚挂上的状态有保护罩，本轮次不掉层
// 
// 四阶段管线设计：
// - 在阶段2 (atDamageReceive) 应用易伤倍率
// ==========================================
class VulnerablePower : public AbstractPower {
public:
    VulnerablePower(int amount)
        : AbstractPower(PowerId::VULNERABLE, amount) {}
    
    // 阶段2: 防御者受到伤害时应用易伤倍率
    float atDamageReceive(float damage, DamageType type, Character* source = nullptr) override;
    
    // 注册轮次结束事件，实现掉层
    void onApply(GameEngine& engine) override;
};

// ==========================================
// 具体状态：中毒 (Poison) - 触发型
// 
// 特性：
// - 回合开始时受到等同于层数的伤害
// - 回合开始时层数 -1
// ==========================================
class PoisonPower : public AbstractPower {
public:
    PoisonPower(int amount)
        : AbstractPower(PowerId::POISON, amount) {}

    void onApply(GameEngine& engine) override;
};

class StrengthPower : public AbstractPower {
public:
    StrengthPower(int amount)
        : AbstractPower(PowerId::STRENGTH, amount) {}
    float atDamageGive(float damage, DamageType type) override;
};

class AgilityPower : public AbstractPower {
public:
    AgilityPower(int amount)
        : AbstractPower(PowerId::AGILITY, amount) {}
    float atBlockGive(float block) override;
};
