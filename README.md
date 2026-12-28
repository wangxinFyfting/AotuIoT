# AotuIoT

Lightweight embedded microservice architecture: layered, component-based, script-configured.

AotuIoT 是一个面向嵌入式设备的轻量级任务与服务框架。项目采用 C11，将通用调度框架、应用业务、中间件、驱动和平台适配分层，并通过 JSON 配置生成任务表和服务表。

## 快速构建

### 环境依赖

- CMake 3.16 或更高版本
- 支持 C11 的 C 编译器，例如 GCC 或 Clang
- Python 3，用于运行代码生成器
- POSIX 构建需要线程库，例如 Linux 下的 pthread

### 1. 生成任务表和服务表

干净源码不保存 `generated/` 目录，构建前需要执行：

```bash
python3 tools/generate_tasks.py
```

生成结果包括：

```text
generated/
├── server/
│   ├── server_table.c
│   ├── task_table.c
│   └── task_table.h
└── application/
    ├── sample_task.c
    ├── power_task.c
    └── display_task.c
```

`generated/server/` 是构建所需的声明式配置表，不应手动修改。`generated/application/` 提供可编辑的回调骨架，当前项目实际业务仍由 `application/app_tasks.c` 提供，骨架文件不参与构建。

检查生成表是否与配置一致：

```bash
python3 tools/generate_tasks.py --check
```

### 2. 构建 POSIX 版本

```bash
cmake -S . -B build \
  -DAUTOIOT_PLATFORM=POSIX \
  -DAUTOIOT_BUILD_TESTS=ON \
  -DCMAKE_BUILD_TYPE=Debug

cmake --build build -j
```

### 3. 运行测试

```bash
ctest --test-dir build --output-on-failure
```

测试覆盖定长类型、JSON 配置、任务生命周期、中间件、服务表、应用集成和代码生成器。

### 4. 运行 Demo

```bash
./build/autoiot_demo --config config/autoiot.json --duration 3
```

Demo 会加载运行配置，初始化应用、中间件和服务，周期性执行 sample、power、display 三个任务，并输出任务状态。

### 构建 MCU 静态库

```bash
cmake -S . -B build-mcu \
  -DAUTOIOT_PLATFORM=MCU \
  -DAUTOIOT_BUILD_TESTS=OFF

cmake --build build-mcu -j
```

MCU 平台适配接口位于 `platform/mcu/`，需要根据目标芯片完善端口实现。

## 框架结构

### 目录结构

```text
AotuIoT/
├── application/          # 应用业务、任务状态、上下文和初始化
├── cfg_file/             # JSON 解析、配置模型和配置加载
├── config/
│   ├── autoiot.json      # 产品运行配置
│   └── task_codegen.json # 任务和服务代码生成配置
├── driver/               # I2C 等基础驱动
├── middle_ware/          # I2C 通道、PMIC、LCD 等功能组件
├── platform/
│   ├── posix/            # Linux/POSIX 模拟和 OSAL 实现
│   ├── mcu/              # MCU 平台适配模板
│   └── autoiot_osal.h    # 操作系统抽象接口
├── server/
│   ├── server.c
│   ├── server.h          # 周期服务与服务生命周期
│   ├── task.c
│   └── task.h            # 通用任务抽象、状态和执行流程
├── tests/                # 单元测试和集成测试
├── tools/
│   └── generate_tasks.py # task/server 代码生成器
├── user_config/          # 产品级组件装配与参数配置
├── CMakeLists.txt
├── autoiot_common.h      # 公共定长类型和通用状态码
└── main.c                # POSIX Demo 入口
```

构建后还会产生以下目录，它们不属于基本源码：

```text
build/                  # POSIX 构建产物
build-mcu/              # MCU 构建产物
generated/              # 代码生成器输出
```

### 分层职责

| 层级 | 主要职责 |
| --- | --- |
| `application` | 实现具体 check/run 业务逻辑，保存任务状态类型、上下文和应用生命周期 |
| `server` | 提供通用 task/server 抽象、初始化、周期调度和状态查询，不包含具体产品业务 |
| `generated/server` | 根据 JSON 定义任务实例、整数索引、状态描述符以及任务与 server 的归属关系 |
| `middle_ware` | 将驱动能力封装为 PMIC、LCD 等应用可使用的功能接口 |
| `driver` | 提供底层总线和设备访问能力 |
| `platform` | 隔离线程、互斥锁、时间、文件和总线等平台差异 |
| `cfg_file` | 解析并校验 JSON 运行配置 |
| `user_config` | 完成产品级参数设置和组件连接 |

### 任务执行模型

一个 server 可以关联多个 task。server 按自身周期依次串行执行任务，task 执行体应保持非阻塞。

任务分为两个阶段：

1. `check`：检查依赖和输入是否就绪。
2. `run`：执行实际业务并发布状态。

执行规则：

- `check` 返回 `AUTOIOT_TASK_RESULT_READY` 时调用 `run`。
- 返回 `AUTOIOT_TASK_RESULT_WAITING` 时跳过本次 `run`。
- 返回负值时任务进入错误状态。
- 不需要依赖检查的任务可以将 `check` 配置为 `false`。

任务使用整数索引标识，运行时依赖通过任务指针和状态接口处理，不进行字符串查找。

### 配置与代码生成

`config/task_codegen.json` 定义：

- task 名称、状态类型和 check/run 回调。
- server 名称、执行周期和 task 列表。
- task 在数组中的顺序决定其整数索引。

新增任务时，先修改 JSON，再重新运行生成器。生成器会检查任务重名、未知任务、重复挂载、未挂载任务、非法周期以及单个 server 超过 16 个任务等错误。

默认情况下，重新生成只更新声明式表，不覆盖已有的 application 回调骨架。只有显式指定 `--force-application` 才会覆盖这些骨架文件。

### 运行配置

`config/autoiot.json` 描述产品型号、服务周期、I2C 总线、中间件设备、任务参数和任务依赖。它属于运行配置，与用于代码生成的 `task_codegen.json` 职责不同。

## 许可证

本项目采用 [MIT License](LICENSE)。
