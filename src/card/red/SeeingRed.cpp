#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class SeeingRedCard final : public CloneableCard<SeeingRedCard> {
public:
    SeeingRedCard() : CloneableCard(CardId::SEEING_RED) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<GainEnergyAction>(
            engine.combatState->player, stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_SEEING_RED() {
    return std::make_shared<SeeingRedCard>();
}
