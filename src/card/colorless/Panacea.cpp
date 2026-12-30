#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class PanaceaCard final : public CloneableCard<PanaceaCard> {
public:
    PanaceaCard() : CloneableCard(CardId::PANACEA) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, combat.player, createPower(PowerId::ARTIFACT, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_PANACEA() {
    return std::make_shared<PanaceaCard>();
}
