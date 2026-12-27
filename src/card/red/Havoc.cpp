#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class HavocCard final : public CloneableCard<HavocCard> {
public:
    HavocCard() : CloneableCard(CardId::HAVOC) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<PlayTopCardAction>(true));
    }
};

std::shared_ptr<AbstractCard> makeCard_HAVOC() {
    return std::make_shared<HavocCard>();
}
