#include "src/relic/AbstractRelic.h"
#include "src/action/LambdaAction.h"
#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"
#include <random>
#include <vector>

class WarpedTongsRelic final : public AbstractRelic {
public:
    WarpedTongsRelic() : AbstractRelic(RelicId::WARPED_TONGS) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::ON_TURN_START,
            [weakSelf](GameEngine& eng, void* context) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (context != self->getOwner() || !eng.combatState) return true;
                // 入队尾确保排在 BasicRules PHASE_PLAYER_TURN_START 的 DrawTurnStartAction 之后，对齐原版 atTurnStartPostDraw
                eng.actionManager.addAction(LambdaAction::make(
                    eng.combatState->player, [](GameEngine& inner, Character*) {
                        auto& combat = *inner.combatState;
                        std::vector<std::shared_ptr<AbstractCard>> upgradeable;
                        for (const auto& c : combat.hand) {
                            if (c && c->canUpgrade()) {
                                upgradeable.push_back(c);
                            }
                        }
                        if (upgradeable.empty()) return;
                        size_t pick = std::uniform_int_distribution<size_t>(
                            0, upgradeable.size() - 1)(combat.combatRng.cardRandomRng);
                        upgradeable[pick]->upgrade();
                    }));
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_WARPED_TONGS() {
    return std::make_shared<WarpedTongsRelic>();
}
