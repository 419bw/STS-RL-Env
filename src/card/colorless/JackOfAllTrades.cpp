#include "src/card/AbstractCard.h"
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/system/RewardSystem.h"

class JackOfAllTradesCard final : public CloneableCard<JackOfAllTradesCard> {
public:
    JackOfAllTradesCard() : CloneableCard(CardId::JACK_OF_ALL_TRADES) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (int i = 0; i < stats().magic; ++i) {
            CardId cid = RewardSystem::rollRandomCombatCard(
                combat.combatRng.cardRandomRng, CardColor::COLORLESS);
            if (cid != CardId::UNKNOWN) {
                engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
                    createCard(cid), PileType::HAND, 1));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_JACK_OF_ALL_TRADES() {
    return std::make_shared<JackOfAllTradesCard>();
}
