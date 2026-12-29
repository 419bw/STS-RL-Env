#include "src/card/AbstractCard.h"
#include "src/action/CardPlayActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class BurningPactCard final : public CloneableCard<BurningPactCard> {
public:
    BurningPactCard() : CloneableCard(CardId::BURNING_PACT) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        if (!engine.combatState->hand.empty()) {
            engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
                PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 1, 1));
        }
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_BURNING_PACT() {
    return std::make_shared<BurningPactCard>();
}
