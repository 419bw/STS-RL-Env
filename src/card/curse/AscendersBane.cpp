#include "src/card/AbstractCard.h"

class AscendersBaneCard final : public CloneableCard<AscendersBaneCard> {
public:
    AscendersBaneCard() : CloneableCard(CardId::ASCENDERS_BANE) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_ASCENDERS_BANE() {
    return std::make_shared<AscendersBaneCard>();
}
