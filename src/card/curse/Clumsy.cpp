#include "src/card/AbstractCard.h"

class ClumsyCard final : public CloneableCard<ClumsyCard> {
public:
    ClumsyCard() : CloneableCard(CardId::CLUMSY) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_CLUMSY() {
    return std::make_shared<ClumsyCard>();
}
