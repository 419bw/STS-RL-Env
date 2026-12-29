#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class LimitBreakCard final : public CloneableCard<LimitBreakCard> {
public:
    LimitBreakCard() : CloneableCard(CardId::LIMIT_BREAK) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        if (auto str = player->getPower(PowerId::STRENGTH)) {
            if (str->getAmount() != 0) {
                engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                    player, player, createPower(PowerId::STRENGTH, str->getAmount())));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_LIMIT_BREAK() {
    return std::make_shared<LimitBreakCard>();
}
