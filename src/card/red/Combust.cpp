#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class CombustCard final : public CloneableCard<CombustCard> {
public:
    CombustCard() : CloneableCard(CardId::COMBUST) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::COMBUST, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_COMBUST() {
    return std::make_shared<CombustCard>();
}
