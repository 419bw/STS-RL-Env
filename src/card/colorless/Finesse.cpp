#include "src/card/AbstractCard.h"
#include "src/action/Actions.h"
#include "src/engine/GameEngine.h"

class FinesseCard final : public CloneableCard<FinesseCard> {
public:
    FinesseCard() : CloneableCard(CardId::FINESSE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(GainBlockAction::fromCard(combat.player, stats().block));
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_FINESSE() {
    return std::make_shared<FinesseCard>();
}
