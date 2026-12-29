#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"
#include "src/system/DeckSystem.h"

class RegretCard final : public CloneableCard<RegretCard> {
public:
    RegretCard() : CloneableCard(CardId::REGRET) {}
    void use(GameEngine&, std::shared_ptr<Character>) override {}
    void upgrade() override {}

    void onEndOfTurnInHand(GameEngine& engine, const std::shared_ptr<AbstractCard>& self) override {
        auto& combat = *engine.combatState;
        int amt = static_cast<int>(combat.hand.size());
        if (amt > 0) {
            engine.actionManager.addAction(std::make_unique<LoseHpAction>(combat.player, amt, combat.player));
        }
        // 对齐原版 dontTriggerOnUseCard 自动结算：不发 ON_CARD_PLAYED / ON_CARD_DISCARDED
        engine.actionManager.addAction(LambdaAction::make(
            combat.player, [self](GameEngine& eng, Character*) {
                DeckSystem::moveToDiscardSilent(eng, self);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_REGRET() {
    return std::make_shared<RegretCard>();
}
