# STS-RL-Env

使用 C++17 编写、面向强化学习训练的类《杀戮尖塔》无头引擎（CMake 项目名 `STS_CPP`）。当前已实现完整 Act 1 宏观流程（地图 / 战斗 / 奖励 / 篝火 / 宝箱 / 商店 / 事件 / 局外选牌）、Ascension 0–20 缩放、13 路确定性 RNG 与 JSON 数据驱动代码生成，附带 Catch2 测试套件及可选的 pybind11 / Gymnasium RL 环境。

> 资产数量与 ID 映射以 [data/](data/) 与 [src/generated/vocab.json](src/generated/vocab.json) 为单一真源，文档不重复维护明细表。当前规模：`45` 卡牌 · `20` Power · `8` 遗物 · `4` 药水 · `25` 怪物 · `21` 遭遇 · `17` 事件/神龛 · `1` 角色（Ironclad），schema hash `0xCA0B7692E0A3FA75`。

## 目录导航

```text
├── CMakeLists.txt             # 构建脚本（STS_Game / STS_Tests / check_data / 可选 sts_env）
├── BUILD_GUIDE.md             # 跨平台编译、ASan/UBSan 调试与 RL 模块构建
├── data/                      # JSON 单一真源（卡牌/遗物/药水/Power/怪物/遭遇/事件/神龛/进阶/经济）
├── tools/gen_data.py          # 数据校验与代码生成器（--check 用于一致性校验）
├── src/
│   ├── generated/             # 自动生成的 *.gen.{h,cpp} 与 vocab.json（勿手改）
│   ├── flow/                  # RunFlow（局外 9 态）与 CombatFlow（局内阶段机）
│   ├── action/                # ActionManager、原子动作与 RunActions / PlayerActions 门面
│   ├── state/                 # RunState（持久层）与 CombatState（战斗易失层）
│   ├── room/                  # EventSystem 与 Act 1 事件 / 神龛实现
│   ├── system/                # DeckSystem / EncounterSystem / RewardSystem（含遗留 ActionSystem.h）
│   ├── card/ power/ relic/ potion/ character/ intent/ map/ core/ event/ rules/ engine/ rl/
│   ├── gamestate/             # 遗留 GameState（待彻底清理）
│   └── test/                  # Catch2 测试（15 unit + 2 integration，63 TEST_CASE，共用 TestHelpers.h）
├── python/                    # Gymnasium 包装与 MaskablePPO 训练脚本（当前仍为 JawWorm 单战场景）
└── docs/
    ├── ARCHITECTURE.md        # 双状态机边界、写入口约定、数据驱动管线与铁律
    ├── API_DICTIONARY.md      # 扩展开发手册：钩子、EventBus、Query 表单与门面速查
    └── 地图生成系统详细分析.md  # 地图路径与房间分配规则推导
```

## 快速开始

### 1. 数据一致性校验

```bash
python3 tools/gen_data.py --check   # Windows 可用 python
```

CMake 检测到 Python3 时也会自动挂载 `check_data`（默认随构建执行）与 `gen_data` 目标。

### 2. 配置、编译与测试

Linux / GCC：

```bash
cmake -B build -S .
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Windows / MinGW：

```powershell
cmake -B cmake_build -S . -G "MinGW Makefiles"
cmake --build cmake_build
ctest --test-dir cmake_build --output-on-failure
```

默认构建产物：

- `STS_Game`：多怪物自动战斗演示程序（[src/main.cpp](src/main.cpp)）
- `STS_Tests`：Catch2 测试套件（`17` 个测试文件 / `63` 个 `TEST_CASE` / `117` 个 `SECTION` / `4403` 条运行期断言，已通过验证）

> 启用可选 RL 模块（`-DBUILD_RL_ENV=ON`）、ASan/UBSan 调试及常见问题见 [BUILD_GUIDE.md](BUILD_GUIDE.md)。

## 扩展与开发约定

- **新增卡牌 / 遗物 / 药水 / Power / 怪物 / 事件**：
  1. 在 `data/` 对应目录新增 JSON（保证类别内 `num_id` 与 `id` 唯一且正整数，遵守既有命名规则）。
  2. 在 `src/` 对应实现目录新增同名 PascalCase `.cpp`（如 `MY_CARD` → `MyCard.cpp`），工厂函数由代码生成器自动生成。
  3. 运行 `python3 tools/gen_data.py` 重新生成 `src/generated/*.gen.{h,cpp}` 与 `vocab.json`（注意 `kDataSchemaHash` 会随 ID/词表变更而更新，影响已有 `.pt` 权重兼容性）。
  4. 状态变更严格走既有门面：局内推入 `engine.actionManager` 队列（`AbstractAction`），局外统一走 `RunActions::*`；`RunFlow` / `AbstractEvent` 负责 `RunPhase` 流转，`EventBus` 回调不直接改 phase。
- **新增测试**：`CMakeLists.txt` 对 `TEST_SOURCES` 显式列举（不自动 glob），新测试 `.cpp` 需手动加入后运行 `ctest`。
- **代码风格与铁律**：C++17，非 MSVC `-Wall -Wextra -Wpedantic`、MSVC `/W4`；随机行为必须使用 `RunState::rng` / `CombatState::combatRng` 的 13 路隔离流；`LambdaAction` 严禁 `[&]` 引用捕获局部变量。详细约束见 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

## 相关文档

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)：架构边界、双状态机、单写入口约定与数据驱动管线
- [docs/API_DICTIONARY.md](docs/API_DICTIONARY.md)：EventBus 频道、Power/Relic/Card/Potion/Event 钩子、Query 表单与门面速查
- [BUILD_GUIDE.md](BUILD_GUIDE.md)：跨平台编译、Sanitizer 调试与 RL 扩展编译
- [docs/地图生成系统详细分析.md](docs/地图生成系统详细分析.md)：地图路径拓扑与房间分配规则
- [third_party/README.md](third_party/README.md)：Catch2 本地 vendored 说明

## 当前边界说明

- 无图形界面，主程序 `STS_Game` 为自动战斗演示，Act 1 完整宏观流程通过 `RunFlow` 与 `TestRunFlow` 驱动验证。
- RL 环境 `STSEnv`（[src/rl/STSEnv.h](src/rl/STSEnv.h)）当前仍封装单怪物 `JawWorm` 对战（72 维观测 / 11 动作），尚未接入完整 Act 1 爬塔。
- `src/gamestate/GameState.*` 与 `src/system/ActionSystem.h` 为遗留文件，主架构已迁移至 `RunState` / `CombatState` / `ActionManager`。
