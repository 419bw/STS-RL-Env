#include "src/card/AbstractCard.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class ExhumeCard final : public CloneableCard<ExhumeCard> {
public:
    ExhumeCard() : CloneableCard(CardId::EXHUME) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::EXHAUST_PILE, SelectionPurpose::MOVE_TO_HAND, 1, 1,
            [](const auto& c) { return c->cardId != CardId::EXHUME; }));
    }
};

std::shared_ptr<AbstractCard> makeCard_EXHUME() {
    return std::make_shared<ExhumeCard>();
}
