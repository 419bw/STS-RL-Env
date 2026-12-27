#include "src/card/AbstractCard.h"

class SlimedCard final : public CloneableCard<SlimedCard> {
public:
    SlimedCard() : CloneableCard(CardId::SLIMED) {}

    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_SLIMED() {
    return std::make_shared<SlimedCard>();
}
