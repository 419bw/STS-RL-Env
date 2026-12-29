#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class FeelNoPainCard final : public CloneableCard<FeelNoPainCard> {
public:
    FeelNoPainCard() : CloneableCard(CardId::FEEL_NO_PAIN) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::FEEL_NO_PAIN, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_FEEL_NO_PAIN() {
    return std::make_shared<FeelNoPainCard>();
}
