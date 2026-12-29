#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include "src/core/Types.h"
#include <memory>

class UpgradeCardAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
public:
    explicit UpgradeCardAction(std::shared_ptr<AbstractCard> card) : targetCard(std::move(card)) {}
    bool update(GameEngine& engine) override;
};

class MoveCardToTopOfDrawAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
public:
    explicit MoveCardToTopOfDrawAction(std::shared_ptr<AbstractCard> card) : targetCard(std::move(card)) {}
    bool update(GameEngine& engine) override;
};

class MakeTempCardAction : public AbstractAction {
    std::shared_ptr<AbstractCard> card;
    PileType targetPile;
    int count;
public:
    MakeTempCardAction(std::shared_ptr<AbstractCard> c, PileType pile, int n = 1)
        : card(std::move(c)), targetPile(pile), count(n) {}
    bool update(GameEngine& engine) override;
};

class SpecificCardExhaustAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
public:
    SpecificCardExhaustAction(std::shared_ptr<AbstractCard> card)
        : targetCard(card) {}
    bool update(GameEngine& engine) override;
};

class MoveCardToHandAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
public:
    MoveCardToHandAction(std::shared_ptr<AbstractCard> card)
        : targetCard(card) {}
    bool update(GameEngine& engine) override;
};

class SpecificCardDiscardAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
public:
    SpecificCardDiscardAction(std::shared_ptr<AbstractCard> card)
        : targetCard(card) {}
    bool update(GameEngine& engine) override;
};

class DrawCardsAction : public AbstractAction {
    int amount;
public:
    DrawCardsAction(int a) : amount(a) {}
    bool update(GameEngine& engine) override;
};

class ShuffleDiscardIntoDrawAction : public AbstractAction {
public:
    ShuffleDiscardIntoDrawAction() = default;
    bool update(GameEngine& engine) override;
};

// 开战初洗牌并把固有牌（后续含瓶装遗物）置顶
class PrepareOpeningDeckAction : public AbstractAction {
public:
    PrepareOpeningDeckAction() = default;
    bool update(GameEngine& engine) override;
};

// 玩家回合开始抽牌：首回合固有牌超过 baseAmount 时全部上手（上限 10）
class DrawTurnStartAction : public AbstractAction {
    int baseAmount;
public:
    explicit DrawTurnStartAction(int a) : baseAmount(a) {}
    bool update(GameEngine& engine) override;
};

// 回合末手牌结算（自触发 -> 虚无消耗），必须在 DiscardHandAction 之前执行
class EndOfTurnHandAction : public AbstractAction {
public:
    EndOfTurnHandAction() = default;
    bool update(GameEngine& engine) override;
};

class DiscardHandAction : public AbstractAction {
public:
    DiscardHandAction() = default;
    bool update(GameEngine& engine) override;
};

// 回合末统一重置所有牌堆的 costForTurn，保留牌（符文金字塔等）也会按原版语义还原费用
class ResetTurnCostsAction : public AbstractAction {
public:
    ResetTurnCostsAction() = default;
    bool update(GameEngine& engine) override;
};
