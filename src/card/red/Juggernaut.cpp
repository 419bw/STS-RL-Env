#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class JuggernautCard final : public CloneableCard<JuggernautCard> {
public:
    JuggernautCard() : CloneableCard(CardId::JUGGERNAUT) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::JUGGERNAUT, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_JUGGERNAUT() {
    return std::make_shared<JuggernautCard>();
}
