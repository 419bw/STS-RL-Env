#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class OfferingCard final : public CloneableCard<OfferingCard> {
public:
    OfferingCard() : CloneableCard(CardId::OFFERING) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<LoseHpAction>(player, kOfferingParams.hpLoss, player));
        engine.actionManager.addAction(std::make_unique<GainEnergyAction>(player, kOfferingParams.energyGain));
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_OFFERING() {
    return std::make_shared<OfferingCard>();
}
