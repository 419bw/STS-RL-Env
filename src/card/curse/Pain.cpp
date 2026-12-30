#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class PainCard final : public CloneableCard<PainCard> {
public:
    PainCard() : CloneableCard(CardId::PAIN) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    void onOtherCardPlayedInHand(GameEngine& engine, const std::shared_ptr<AbstractCard>&) override {
        auto& combat = *engine.combatState;
        // 对齐原版 addToTop(LoseHPAction)
        engine.actionManager.addActionToFront(
            std::make_unique<LoseHpAction>(combat.player, 1, combat.player));
    }
};

std::shared_ptr<AbstractCard> makeCard_PAIN() {
    return std::make_shared<PainCard>();
}
