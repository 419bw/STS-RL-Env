#pragma once

#include <algorithm>
#include <string>
#include <memory>
#include "src/core/Types.h"
#include "src/core/ForwardDeclarations.h"
#include "src/generated/CardData.gen.h"

// ==========================================
// AbstractCard - 卡牌基类
//
// 静态元数据由 src/generated/CardData.gen.h 提供，
// 可变实例状态集中在本类以便深拷贝 clone()。
// ==========================================

class AbstractCard {
public:
    CardId cardId = CardId::UNKNOWN;
    std::string id;
    CardColor color = CardColor::RED;
    CardRarity rarity = CardRarity::COMMON;
    CardType type = CardType::ATTACK;
    CardTarget targetType = CardTarget::ENEMY;

    // 可变实例状态（clone() 完整拷贝）
    int cost = 0;
    int costForTurn = -99;
    int energyOnUse = 0;
    bool upgraded = false;
    int upgradeCount = 0;
    bool isExhaust = false;
    bool isEthereal = false;
    bool isInnate = false;
    bool isUnplayable = false;
    bool isStrike = false;
    bool freeToPlayOnce = false;  // 跨回合保留直到打出（如预谋）

    explicit AbstractCard(CardId cid)
        : cardId(cid) {
        const CardDef& d = getCardDef(cid);
        id = d.name;
        color = d.color;
        rarity = d.rarity;
        type = d.type;
        targetType = d.target;
        applyStats(d.base);
    }

    AbstractCard(std::string i, int c, CardType t, CardTarget target)
        : id(std::move(i)), type(t), targetType(target), cost(c) {}
    virtual ~AbstractCard() = default;

    const CardDef& def() const { return getCardDef(cardId); }
    const CardStats& stats() const {
        const CardDef& d = getCardDef(cardId);
        return upgraded ? d.upgraded : d.base;
    }

    virtual void upgrade() {
        upgraded = true;
        upgradeCount++;
        if (cardId != CardId::UNKNOWN) {
            applyStats(getCardDef(cardId).upgraded);
        }
    }

    virtual bool canUpgrade() const {
        return !upgraded && type != CardType::STATUS && type != CardType::CURSE;
    }

    int getEffectiveCost() const {
        return costForTurn != -99 ? costForTurn : cost;
    }

    // 对齐原版 AbstractCard.setCostForTurn：统一拦截 X 费（-1）与不可打出牌（-2）
    void setCostForTurn(int newCost) {
        if (cost < 0) return;
        costForTurn = std::max(0, newCost);
    }

    // 供需要按战斗状态动态调整基础费用的卡牌覆盖（如以血还血）
    virtual int resolveBaseCost(const CombatState&) const {
        return getEffectiveCost();
    }

    virtual bool canUse(GameEngine&, const std::shared_ptr<Character>&) const {
        return !isUnplayable;
    }

    virtual void use(GameEngine& engine, std::shared_ptr<Character> target) = 0;
    // 回合末仍在手牌中的自触发效果，先于虚无消耗与金字塔弃牌判定执行
    virtual void onEndOfTurnInHand(GameEngine&, const std::shared_ptr<AbstractCard>&) {}
    // 其他牌判定能否打出时自身仍在手牌中的拦截（如凡庸限制每回合最多 3 张）
    virtual bool canPlayOtherCardInHand(GameEngine&, const AbstractCard&) const { return true; }
    // 其他牌打出时自身仍在手牌中的被动触发（如疼痛扣血）
    virtual void onOtherCardPlayedInHand(GameEngine&, const std::shared_ptr<AbstractCard>&) {}
    // 被消耗时触发（如哨卫回费）
    virtual void onExhaust(GameEngine&, const std::shared_ptr<AbstractCard>&) {}
    // 从主卡组移除或变化时触发（如寄生扣最大生命）
    virtual void onRemoveFromMasterDeck(GameEngine&) {}
    virtual std::shared_ptr<AbstractCard> clone() const = 0;

protected:
    void applyStats(const CardStats& s) {
        cost = s.cost;
        isExhaust = (s.flags & CARD_FLAG_EXHAUST) != 0;
        isEthereal = (s.flags & CARD_FLAG_ETHEREAL) != 0;
        isInnate = (s.flags & CARD_FLAG_INNATE) != 0;
        isUnplayable = (s.flags & CARD_FLAG_UNPLAYABLE) != 0;
        isStrike = (s.flags & CARD_FLAG_STRIKE) != 0;
    }
};

template <typename Derived>
class CloneableCard : public AbstractCard {
public:
    using AbstractCard::AbstractCard;

    std::shared_ptr<AbstractCard> clone() const override {
        return std::make_shared<Derived>(static_cast<const Derived&>(*this));
    }
};
