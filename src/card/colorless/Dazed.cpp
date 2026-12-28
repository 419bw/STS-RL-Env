#include "src/card/AbstractCard.h"

class DazedCard final : public CloneableCard<DazedCard> {
public:
    DazedCard() : CloneableCard(CardId::DAZED) {}

    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_DAZED() {
    return std::make_shared<DazedCard>();
}
