#include "src/card/AbstractCard.h"
#include "src/action/DeckActions.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"
#include "src/system/DeckSystem.h"

class ImpatienceCard final : public CloneableCard<ImpatienceCard> {
public:
    ImpatienceCard() : CloneableCard(CardId::IMPATIENCE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        int drawAmt = stats().magic;
        // 对齐原版 ConditionalDrawAction：结算时手牌不含攻击牌才抽牌
        engine.actionManager.addAction(LambdaAction::make(
            combat.player, [drawAmt](GameEngine& eng, Character*) {
                for (const auto& c : eng.combatState->hand) {
                    if (c && c->type == CardType::ATTACK) return;
                }
                DeckSystem::drawCards(eng, drawAmt);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_IMPATIENCE() {
    return std::make_shared<ImpatienceCard>();
}
