#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class BandageUpCard final : public CloneableCard<BandageUpCard> {
public:
    BandageUpCard() : CloneableCard(CardId::BANDAGE_UP) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<HealAction>(combat.player, stats().magic));
    }
};

std::shared_ptr<AbstractCard> makeCard_BANDAGE_UP() {
    return std::make_shared<BandageUpCard>();
}
