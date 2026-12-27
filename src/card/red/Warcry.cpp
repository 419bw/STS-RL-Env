#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class WarcryCard final : public CloneableCard<WarcryCard> {
public:
    WarcryCard() : CloneableCard(CardId::WARCRY) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::PUT_ON_TOP_OF_DRAW, 1, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_WARCRY() {
    return std::make_shared<WarcryCard>();
}
