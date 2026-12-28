#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class ImperviousCard final : public CloneableCard<ImperviousCard> {
public:
    ImperviousCard() : CloneableCard(CardId::IMPERVIOUS) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            engine.combatState->player, stats().block));
    }
};

std::shared_ptr<AbstractCard> makeCard_IMPERVIOUS() {
    return std::make_shared<ImperviousCard>();
}
