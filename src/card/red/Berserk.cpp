#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class BerserkCard final : public CloneableCard<BerserkCard> {
public:
    BerserkCard() : CloneableCard(CardId::BERSERK) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::VULNERABLE, stats().magic)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::BERSERK, 1)));
    }
};

std::shared_ptr<AbstractCard> makeCard_BERSERK() {
    return std::make_shared<BerserkCard>();
}
