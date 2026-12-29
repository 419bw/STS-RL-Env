# STS-RL-Env 编译指南

构建入口与源文件清单以 [CMakeLists.txt](CMakeLists.txt) 为准，本文不再手工维护源文件列表。

## 前置检查：数据生成一致性

在配置或提交前确认 `src/generated/` 与 `data/*.json` 同步：

```bash
python3 tools/gen_data.py --check   # Windows 可用 python
```

若提示过期，先执行 `python3 tools/gen_data.py` 重新生成。CMake 检测到 Python3 时也会自动挂载 `check_data`（默认随构建执行）与 `gen_data` 目标。

## CMake 编译（推荐）

### Linux / GCC

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

运行演示：

```bash
./build/bin/STS_Game
```

### Windows / MinGW

```powershell
cmake -B cmake_build -S . -G "MinGW Makefiles"
cmake --build cmake_build
ctest --test-dir cmake_build --output-on-failure
```

运行演示：

```powershell
.\cmake_build\bin\STS_Game.exe
```

> 使用 MSVC / Visual Studio 时省略 `-G "MinGW Makefiles"` 即可。

## Debug 与 Sanitizer（ASan / UBSan）

在 Linux（GCC / Clang）下排查内存越界、悬垂引用、未定义行为时使用：

```bash
cmake -B build_asan -S . \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build build_asan -j
ctest --test-dir build_asan --output-on-failure
```

运行完毕后如不需保留调试产物，直接删除 `build_asan/` 即可。

## RL 训练环境编译（可选）

### 1. 安装 Python 依赖

```bash
pip install pybind11 stable-baselines3 sb3-contrib gymnasium numpy
```

### 2. 配置并编译

Linux / GCC：

```bash
cmake -B build_rl -S . -DBUILD_RL_ENV=ON -Dpybind11_DIR="$(python3 -m pybind11 --cmakedir)"
cmake --build build_rl -j
```

Windows / MinGW：

```powershell
cmake -B cmake_build_rl -S . -G "MinGW Makefiles" -DBUILD_RL_ENV=ON -Dpybind11_DIR="$(python -m pybind11 --cmakedir)"
cmake --build cmake_build_rl
```

MSVC：

```powershell
cmake -B cmake_build_rl -S . -DBUILD_RL_ENV=ON -Dpybind11_DIR="$(python -m pybind11 --cmakedir)"
cmake --build cmake_build_rl
```

编译产物为 `sts_env*.so`（Linux）或 `sts_env*.pyd`（Windows）。

### 3. MinGW 运行时 DLL（仅 Windows MinGW）

MinGW 生成的 `.pyd` 依赖运行时 DLL，若导入报 `DLL load failed`，将以下 DLL 复制到 `.pyd` 同目录（路径按本机 MinGW 安装目录调整）：

```powershell
Copy-Item "G:\mingw64\bin\libgcc_s_seh-1.dll","G:\mingw64\bin\libwinpthread-1.dll","G:\mingw64\bin\libstdc++-6.dll" -Destination "cmake_build_rl\"
```

### 4. 验证导入与训练

```bash
python3 -c "import sys; sys.path.insert(0, 'build_rl'); import sts_env; env = sts_env.STSEnv(0); print('obs:', len(env.reset()), 'actions:', env.action_space_size())"
```

```bash
cd python
python3 train_jawworm.py
```

> 注意：`python/train_jawworm.py` 默认搜索的扩展目录可能与 `build_rl` / `cmake_build_rl` 不同，按实际输出目录调整 `sys.path` 或拷贝扩展模块。

## 常见构建问题

| 现象 | 原因与处理 |
| --- | --- |
| `Generated files out of date` | `data/*.json` 改动后未重生；运行 `python3 tools/gen_data.py`（或构建 `gen_data` 目标） |
| 新增测试未运行 | `CMakeLists.txt` 中 `TEST_SOURCES` 为显式列表，需手动添加新 `.cpp` 后重新构建 |
| `Could not find pybind11` | 安装 `pybind11` 并通过 `-Dpybind11_DIR=...` 指定 CMake 目录 |
| MSVC `LNK1104: cannot open file 'python3xx.lib'` | 使用 Release 配置，或确认 Python 安装了开发库 / 改用 MinGW |
| `ImportError: DLL load failed` | 检查 `.pyd` 所在目录是否在 `sys.path` 且 MinGW 运行时 DLL 已就位 |
