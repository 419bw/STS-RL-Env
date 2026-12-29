#include "src/card/AbstractCard.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"

class ParasiteCard final : public CloneableCard<ParasiteCard> {
public:
    ParasiteCard() : CloneableCard(CardId::PARASITE) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    void onRemoveFromMasterDeck(GameEngine& engine) override {
        RunActions::decreaseMaxHp(engine, stats().magic);
    }
};

std::shared_ptr<AbstractCard> makeCard_PARASITE() {
    return std::make_shared<ParasiteCard>();
}
