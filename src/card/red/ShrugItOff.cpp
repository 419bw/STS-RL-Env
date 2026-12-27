#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class ShrugItOffCard final : public CloneableCard<ShrugItOffCard> {
public:
    ShrugItOffCard() : CloneableCard(CardId::SHRUG_IT_OFF) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            combat.player, stats().block));
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_SHRUG_IT_OFF() {
    return std::make_shared<ShrugItOffCard>();
}
