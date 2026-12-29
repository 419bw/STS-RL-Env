#include "src/potion/AbstractPotion.h"
#include "src/action/DeckActions.h"
#include "src/engine/GameEngine.h"

class SwiftPotion final : public AbstractPotion {
public:
    SwiftPotion() : AbstractPotion(PotionId::SWIFT_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<DrawCardsAction>(
            kSwiftPotionParams.draw));
    }
};

std::shared_ptr<AbstractPotion> makePotion_SWIFT_POTION() {
    return std::make_shared<SwiftPotion>();
}
