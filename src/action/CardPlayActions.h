#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include "src/core/Types.h"
#include <memory>

struct CardPlayOptions {
    bool freeToPlay   = false; // Havoc / 双发 / 混沌药水：不扣费（X 费仍读取当前能量）
    bool forceExhaust = false; // Havoc：结算完强制消耗（能力牌除外）
    int  resolvedCost = 0;     // 仅 freeToPlay == false 时生效，由调用方完成 CardCostQuery 后传入
};

class PlayCardAction : public AbstractAction {
    std::shared_ptr<AbstractCard> card;
    std::shared_ptr<Character> target;
    CardPlayOptions options;
public:
    PlayCardAction(std::shared_ptr<AbstractCard> c,
                   std::shared_ptr<Character> tgt,
                   CardPlayOptions opts = {});
    bool update(GameEngine& engine) override;
};

class PlayTopCardAction : public AbstractAction {
    bool exhaust;
public:
    explicit PlayTopCardAction(bool exhaustCard = false) : exhaust(exhaustCard) {}
    bool update(GameEngine& engine) override;
};

class UseCardAction : public AbstractAction {
    std::shared_ptr<AbstractCard> targetCard;
    bool forceExhaust;
public:
    UseCardAction(std::shared_ptr<AbstractCard> card, bool forceExhaustCard = false)
        : targetCard(std::move(card)), forceExhaust(forceExhaustCard) {}
    bool update(GameEngine& engine) override;
};

class RequestCardSelectionAction : public AbstractAction {
    PileType sourcePileType;
    SelectionPurpose purpose;
    int minSelection;
    int maxSelection;
public:
    RequestCardSelectionAction(
        PileType pileType,
        SelectionPurpose p,
        int minAmt = 1,
        int maxAmt = 1
    ) : sourcePileType(pileType), purpose(p), minSelection(minAmt), maxSelection(maxAmt) {}

    bool update(GameEngine& engine) override;
};
