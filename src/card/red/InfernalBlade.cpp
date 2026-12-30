#include "src/card/AbstractCard.h"
#include "src/action/DeckActions.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/system/RewardSystem.h"

class InfernalBladeCard final : public CloneableCard<InfernalBladeCard> {
public:
    InfernalBladeCard() : CloneableCard(CardId::INFERNAL_BLADE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        CardId cid = RewardSystem::rollRandomCombatCard(
            engine.combatState->combatRng.cardRandomRng, CardColor::RED, CardType::ATTACK);
        if (cid == CardId::UNKNOWN) return;

        auto card = createCard(cid);
        if (card->getEffectiveCost() > 0) {
            card->costForTurn = 0;
        }
        engine.actionManager.addAction(std::make_unique<MakeTempCardAction>(
            card, PileType::HAND, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_INFERNAL_BLADE() {
    return std::make_shared<InfernalBladeCard>();
}
