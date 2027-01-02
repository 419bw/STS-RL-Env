#include "src/card/AbstractCard.h"

class WritheCard final : public CloneableCard<WritheCard> {
public:
    WritheCard() : CloneableCard(CardId::WRITHE) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}
};

std::shared_ptr<AbstractCard> makeCard_WRITHE() {
    return std::make_shared<WritheCard>();
}
