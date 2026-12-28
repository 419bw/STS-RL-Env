#include "src/card/AbstractCard.h"

class InjuryCard final : public CloneableCard<InjuryCard> {
public:
    InjuryCard() : CloneableCard(CardId::INJURY) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_INJURY() {
    return std::make_shared<InjuryCard>();
}
