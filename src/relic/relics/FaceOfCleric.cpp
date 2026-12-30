#include "src/relic/AbstractRelic.h"
#include "src/engine/GameEngine.h"
#include "src/event/EventBus.h"

class FaceOfClericRelic final : public AbstractRelic {
public:
    FaceOfClericRelic() : AbstractRelic(RelicId::FACE_OF_CLERIC) {}

    void onEquip(GameEngine& engine, Character* target) override {
        AbstractRelic::onEquip(engine, target);

        std::weak_ptr<AbstractRelic> weakSelf = shared_from_this();
        engine.eventBus.subscribe(EventType::PHASE_BATTLE_END,
            [weakSelf](GameEngine& eng, void*) -> bool {
                auto self = weakSelf.lock();
                if (!self) return false;
                if (!eng.combatState) return true;
                auto& combat = *eng.combatState;
                if (!combat.isPlayerDead && combat.hasKilledMonster &&
                    combat.player && combat.player->current_hp > 0) {
                    combat.player->increaseMaxHp(kFaceOfClericParams.maxHp);
                }
                return true;
            });
    }
};

std::shared_ptr<AbstractRelic> makeRelic_FACE_OF_CLERIC() {
    return std::make_shared<FaceOfClericRelic>();
}
