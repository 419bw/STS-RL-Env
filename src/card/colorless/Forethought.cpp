#include "src/card/AbstractCard.h"
#include "src/action/CardPlayActions.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"
#include "src/system/DeckSystem.h"

class ForethoughtCard final : public CloneableCard<ForethoughtCard> {
public:
    ForethoughtCard() : CloneableCard(CardId::FORETHOUGHT) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        bool chooseAny = upgraded;
        engine.actionManager.addAction(LambdaAction::make(
            combat.player, [chooseAny](GameEngine& eng, Character*) {
                auto& c = *eng.combatState;
                if (c.hand.empty()) return;
                // 对齐原版 ForethoughtAction：未升级且仅剩 1 张手牌时自动置底免选
                if (!chooseAny && c.hand.size() == 1) {
                    auto only = c.hand.front();
                    if (only->cost > 0) {
                        only->freeToPlayOnce = true;
                    }
                    DeckSystem::moveToBottomOfDraw(eng, only);
                    return;
                }
                int minSel = chooseAny ? 0 : 1;
                int maxSel = chooseAny ? 99 : 1;
                eng.actionManager.addActionToFront(std::make_unique<RequestCardSelectionAction>(
                    PileType::HAND, SelectionPurpose::PUT_ON_BOTTOM_OF_DRAW_FREE, minSel, maxSel));
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_FORETHOUGHT() {
    return std::make_shared<ForethoughtCard>();
}
