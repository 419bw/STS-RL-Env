#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include <memory>
#include <string>

class DummyAction : public AbstractAction {
    std::string name;
public:
    DummyAction(std::string n) : name(n) {}
    bool update(GameEngine& engine) override;
};

class RollAllMonsterIntentsAction : public AbstractAction {
public:
    RollAllMonsterIntentsAction() = default;
    bool update(GameEngine& engine) override;
};

class MonsterTakeTurnAction : public AbstractAction {
    std::shared_ptr<Monster> monster;
public:
    MonsterTakeTurnAction(std::shared_ptr<Monster> m) : monster(m) {}
    bool update(GameEngine& engine) override;
};

class ResetAllBrainsAction : public AbstractAction {
public:
    ResetAllBrainsAction() = default;
    bool update(GameEngine& engine) override;
};
