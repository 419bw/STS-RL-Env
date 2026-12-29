#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class EntrenchCard final : public CloneableCard<EntrenchCard> {
public:
    EntrenchCard() : CloneableCard(CardId::ENTRENCH) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        if (player->block > 0) {
            engine.actionManager.addAction(std::make_unique<GainBlockAction>(
                player, player->block));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_ENTRENCH() {
    return std::make_shared<EntrenchCard>();
}
