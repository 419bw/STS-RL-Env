#include "src/card/AbstractCard.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class DeepBreathCard final : public CloneableCard<DeepBreathCard> {
public:
    DeepBreathCard() : CloneableCard(CardId::DEEP_BREATH) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        // 对齐原版：仅当弃牌堆非空时才把弃牌堆洗入抽牌堆并打乱整个抽牌堆，为空时不洗牌
        engine.actionManager.addAction(std::make_unique<ShuffleDiscardIntoDrawAction>());
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_DEEP_BREATH() {
    return std::make_shared<DeepBreathCard>();
}
