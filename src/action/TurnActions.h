#pragma once

#include "AbstractAction.h"
#include "src/core/ForwardDeclarations.h"
#include <memory>
#include <string>
#include <vector>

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

// 将存活的母体怪物按当前血量替换为分裂子体（跳过死亡事件与奖励）
class SplitMonsterAction : public AbstractAction {
    std::shared_ptr<Monster> parent;
    std::vector<std::shared_ptr<Monster>> children;
public:
    SplitMonsterAction(std::shared_ptr<Monster> p,
                       std::vector<std::shared_ptr<Monster>> spawned)
        : parent(std::move(p)), children(std::move(spawned)) {}
    bool update(GameEngine& engine) override;
};

class EscapeAction : public AbstractAction {
    std::shared_ptr<Monster> monster;
public:
    explicit EscapeAction(std::shared_ptr<Monster> m) : monster(std::move(m)) {}
    bool update(GameEngine& engine) override;
};
