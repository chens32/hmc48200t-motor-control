# HMC48200T Motor Control

面向 **TI F280039C / DRV8353** 的模块化电机控制固件开发资料。
本仓库是维护中的开发源码快照，**不是经过实机认证的电机驱动产品或可直接刷写的固件发布版**。

## 项目状态

| 内容 | 状态 |
| --- | --- |
| 可移植状态机、参数、故障模型 | 提供源码与主机测试 |
| HMC48200T Rev A 板级绑定 | pre-silicon；信号配置仍受证据门禁限制 |
| F28003x 目标工程 | compile-only；不配置功率输出外设 |
| alpha.31 CCS 自有适配模块 | 独立保留的源文件片段；未接入 SDK 构建 |
| 完整 FOC / 电机辨识运行 | 本公开快照不承诺开箱可用 |
| 硬件、功率、温升和电机验证 | 不以主机测试或历史文档代替当前实测 |

硬件设计背景：20–60 V 母线、标称 48 V、目标持续母线电流 50 A、目标相电流峰值 200 A。
这些是设计目标，不是已验证额定值。接口预留也不表示通信协议已实现。

## 源码范围

- `firmware/common/`：项目自有状态机、参数与故障基础层。
- `firmware/boards/hmc48200t-rev-a/`：设计证据约束下的板级绑定。
- `firmware/platforms/ti-c2000-f28003x/`：不驱动功率输出的 TI 目标编译基础。
- `firmware/tests/`：平台无关的 C 主机测试。
- `ports/ccs-hmc48200t-alpha31/`：从本地 alpha.31 工作副本保留的 HMC 专用模块与诊断说明；不是完整 CCS 工程，不能单独构建或刷写。
- `tools/`、`standards/`、`verification/`：验证工具、工程规范与历史证据边界。

完整文件来源及导入前 SHA256 见 [source-snapshot.json](docs/source-snapshot.json)。
本仓库从独立快照初始化，**没有导入原仓库 Git 历史、凭证、个人配置、TI FAST 二进制库、vendor lab 源码或生成的固件镜像**。

## 快速验证：不需要开发板

依赖：Python 3.10+、CMake 3.20+、支持 C99 的 C 编译器。

```sh
python -m unittest discover -s tools/tests
python tools/validate_repo.py
python tools/verify_pre_silicon_platform.py
cmake -S . -B build/host -DHMC_BUILD_HOST_TESTS=ON
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

主机测试仅验证软件模型和配置规则，不验证真实 ADC、PWM、保护延迟、Flash 烧写或电机行为。
TI 交叉构建需另行安装外部工具链，见 [平台说明](firmware/platforms/ti-c2000-f28003x/README.md)。

## 安全边界

- 本仓库的 pre-silicon 目标不允许用于电机启动；引脚、极性、电压域和复位行为须先完成直接硬件核对。
- 后续台架调试从 **24 V 限流**条件开始；连接与禁用态检查通过前，不得使能 PWM 或启动电机。
- 不把仿真、编译通过或历史测试结果当作额定功率与短路耐受结论。
- 改动保护、采样标定、Flash 布局或板级绑定，需要明确硬件版本、证据和人工审核。
- 断电不等于母线电容放电完成；任何接线或检修前先确认残余电压。
- 本次公开整理没有执行下载、清故障、ARM、PWM 使能或电机运行。

详见 [安全说明](SAFETY.md) 和 [当前验证状态](docs/verification-status.md)。

## 参与维护

提交问题请使用 [Issues](https://github.com/chens32/hmc48200t-motor-control/issues)，修改通过 Pull Request 进入 `main`。
参见 [贡献指南](CONTRIBUTING.md)、[安全报告政策](SECURITY.md)、[变更记录](CHANGELOG.md) 和 [维护说明](docs/maintenance.md)。

**许可尚未选择**：本次公开不自动将所有文件授予 MIT/Apache 等统一许可证；现有版权声明保持不变。详见 [NOTICE.md](NOTICE.md)。

## English summary

Development snapshot for an F280039C / DRV8353 motor-control platform. Portable host tests and an output-disabled pre-silicon foundation are included. The alpha.31 port contains project-specific source fragments only, not a complete vendor SDK or runnable CCS distribution. No production, hardware-safety, current-rating, or motor-operation qualification is claimed.
