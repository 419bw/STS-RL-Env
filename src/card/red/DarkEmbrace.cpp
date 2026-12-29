#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DarkEmbraceCard final : public CloneableCard<DarkEmbraceCard> {
public:
    DarkEmbraceCard() : CloneableCard(CardId::DARK_EMBRACE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::DARK_EMBRACE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_DARK_EMBRACE() {
    return std::make_shared<DarkEmbraceCard>();
}
