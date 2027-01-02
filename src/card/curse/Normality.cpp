#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"

class NormalityCard final : public CloneableCard<NormalityCard> {
public:
    NormalityCard() : CloneableCard(CardId::NORMALITY) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    bool canPlayOtherCardInHand(GameEngine& engine, const AbstractCard&) const override {
        return engine.combatState->cardsPlayedThisTurn < 3;
    }
};

std::shared_ptr<AbstractCard> makeCard_NORMALITY() {
    return std::make_shared<NormalityCard>();
}
