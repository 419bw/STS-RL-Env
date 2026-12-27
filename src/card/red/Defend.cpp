#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/utils/Logger.h"

class DefendCard final : public CloneableCard<DefendCard> {
public:
    DefendCard() : CloneableCard(CardId::DEFEND) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        STS_LOG(combat, "打出了 防御!\n");
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            combat.player, stats().block));
    }
};

std::shared_ptr<AbstractCard> makeCard_DEFEND() {
    return std::make_shared<DefendCard>();
}
