#pragma once

#include "AbstractRelic.h"
#include "src/core/ForwardDeclarations.h"
#include "src/core/Types.h"

// ==========================================
// 具体遗物：金刚杵 - 每次打出攻击牌产生额外效果
// ==========================================
class CustomVajraRelic : public AbstractRelic {
public:
    CustomVajraRelic() : AbstractRelic(RelicId::CUSTOM_VAJRA) {}
    void onEquip(GameEngine& engine, Character* target) override;
};

// ==========================================
// 具体遗物：化学物X (Chemical X) - 为X费牌注入额外能量
// ==========================================
class ChemicalXRelic : public AbstractRelic {
public:
    ChemicalXRelic() : AbstractRelic(RelicId::CHEMICAL_X) {}
    void onEquip(GameEngine& engine, Character* target) override;
};

// ==========================================
// 具体遗物：鸟居
//
// 效果：受到不大于 maxHpLoss 的实际扣血时，改为 overrideHpLoss
// 注意：这是在护甲之后触发，只影响伤害扣血
// 阶段：在 onActualHpLoss 生效（只对伤害生效）
// ==========================================
class ToriiRelic : public AbstractRelic {
public:
    ToriiRelic() : AbstractRelic(RelicId::TORII) {}

    int onActualHpLoss(int hpLoss, DamageType type) override {
        if (hpLoss > 0 && hpLoss <= kToriiParams.maxHpLoss) {
            return kToriiParams.overrideHpLoss;
        }
        return hpLoss;
    }
};

// ==========================================
// 具体遗物：钨合金棍
//
// 效果：受到的所有血量减少都减 hpLossReduction
// 注意：对所有掉血生效（伤害、中毒、献祭等）
// 阶段：在 modifyHpLoss 生效（在 loseHp 中调用）
// ==========================================
class TungstenRodRelic : public AbstractRelic {
public:
    TungstenRodRelic() : AbstractRelic(RelicId::TUNGSTEN_ROD) {}

    int modifyHpLoss(int amount) const override {
        return std::max(0, amount - kTungstenRodParams.hpLossReduction);
    }
};

// ==========================================
// 具体遗物：符文圆顶 (Runic Dome)
//
// 效果：看不到敌人的意图
// 原理：遮挡视野，敌人意图对玩家显示为 UNKNOWN
// ==========================================
class RunicDomeRelic : public AbstractRelic {
public:
    RunicDomeRelic() : AbstractRelic(RelicId::RUNIC_DOME) {}

    bool canSeeEnemyIntents() const override { return false; }
};
