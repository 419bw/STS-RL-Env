#include "src/card/AbstractCard.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class PurityCard final : public CloneableCard<PurityCard> {
public:
    PurityCard() : CloneableCard(CardId::PURITY) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 0, stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_PURITY() {
    return std::make_shared<PurityCard>();
}
