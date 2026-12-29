#include "src/card/AbstractCard.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class DualWieldCard final : public CloneableCard<DualWieldCard> {
public:
    DualWieldCard() : CloneableCard(CardId::DUAL_WIELD) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::DUPLICATE_TO_HAND, 1, 1,
            [](const auto& c) {
                return c->type == CardType::ATTACK || c->type == CardType::POWER;
            },
            stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_DUAL_WIELD() {
    return std::make_shared<DualWieldCard>();
}
