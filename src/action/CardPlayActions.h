#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include "src/core/Types.h"
#include <memory>

enum class CardAfterPlay {
    NORMAL,   // 能力牌消失 / 消耗牌进消耗堆 / 其余进弃牌堆
    EXHAUST,  // 强制进消耗堆（能力牌生效后仍消失，不触发消耗）
    PURGE     // 仅从 limbo 移除销毁（不进弃/消耗堆，不发 ON_CARD_EXHAUSTED）
};

struct CardPlayOptions {
    bool freeToPlay      = false; // Havoc / 双发 / 混沌药水：不扣费（X 费仍读取当前能量）
    bool recheckLegality = false; // 手牌入口已同步校验为 false；自动打/重放为 true
    int  resolvedCost    = 0;     // 仅 freeToPlay == false 时生效，由调用方完成 CardCostQuery 后传入
    CardAfterPlay afterPlay = CardAfterPlay::NORMAL;
};

bool canPlayCard(GameEngine& engine,
                 const std::shared_ptr<AbstractCard>& card,
                 const std::shared_ptr<Character>& target);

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
    CardAfterPlay afterPlay;
public:
    UseCardAction(std::shared_ptr<AbstractCard> card, CardAfterPlay mode = CardAfterPlay::NORMAL)
        : targetCard(std::move(card)), afterPlay(mode) {}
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
