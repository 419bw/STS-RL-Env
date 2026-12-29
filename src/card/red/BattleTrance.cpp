#include "src/card/AbstractCard.h"
#include "src/action/DeckActions.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class BattleTranceCard final : public CloneableCard<BattleTranceCard> {
public:
    BattleTranceCard() : CloneableCard(CardId::BATTLE_TRANCE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(stats().magic));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::NO_DRAW, 1)));
    }
};

std::shared_ptr<AbstractCard> makeCard_BATTLE_TRANCE() {
    return std::make_shared<BattleTranceCard>();
}
