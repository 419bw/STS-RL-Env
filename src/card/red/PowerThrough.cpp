#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"

class PowerThroughCard final : public CloneableCard<PowerThroughCard> {
public:
    PowerThroughCard() : CloneableCard(CardId::POWER_THROUGH) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            createCard(CardId::WOUND), PileType::HAND, stats().magic));
        engine.actionManager.addAction(GainBlockAction::fromCard(
            engine.combatState->player, stats().block));
    }
};

std::shared_ptr<AbstractCard> makeCard_POWER_THROUGH() {
    return std::make_shared<PowerThroughCard>();
}
