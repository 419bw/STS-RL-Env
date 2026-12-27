#include "src/card/AbstractCard.h"

class WoundCard final : public CloneableCard<WoundCard> {
public:
    WoundCard() : CloneableCard(CardId::WOUND) {}

    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_WOUND() {
    return std::make_shared<WoundCard>();
}
