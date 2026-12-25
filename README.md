# 基于LoRa和NB-IoT的一体化农业检测系统

#### 介绍
这是一个基于STM32F103C8T6开发的农业检测项目。各个节点之间通过LoRa模块通信，终端将收集到的数据通过NB-IoT发送到云服务器

#### 项目与答辩参考

[项目总结与答辩参考](项目总结与答辩参考.md)：架构、技术栈、硬件引脚、传感器原理、通信协议、运行流程、实现边界及答辩问答。

#### 软件架构

固件采用标准嵌入式 **5 层架构**（`third_party` → `bsp` → `drivers` → `services` → `apps`）：

```text
LoRa-NB-IoT/
├── third_party/    # L1 厂商/第三方库：CMSIS 与 STM32F10x StdPeriph
├── bsp/            # L2 片上外设 BSP：adc、delay、hi2c、si2c、sys、uart
├── drivers/        # L3 外设与通信驱动：hmi(oled/key/led/buzzer)、sensors(5路传感器)、actuators(预留)、comm(lora/nbiot)
├── services/       # L4 协议与服务层：protocol(JSON编解码)、transport(LoRa/NB-IoT传输)、ui(OLED基础框架)、system(系统初始化与中断)
├── apps/           # L5 按角色对称拆分的应用层（仅 inc/ + src/）
│   ├── node/       #   采集节点（DEVICE_NODE）：main_node、acquisition、control_node、display_node
│   ├── gateway/    #   网关端（DEVICE_GATEWAY）：main_gateway、transmission、control_gateway、display_gateway
│   └── actuator/   #   执行器节点（DEVICE_ACTUATOR，预留骨架）：main_actuator、control_actuator、display_actuator
├── flash.ps1       # 一键编译、同步 EIDE 配置与双 ST-Link 自动烧录脚本
└── 清理.cmd         # 工程构建产物与 IDE 缓存清理脚本
```

常用构建与烧录命令（PowerShell）：

```powershell
.\flash.ps1 all -BuildOnly   # 仅编译 node 与 gateway
.\flash.ps1 -SyncEide        # 将 flash.ps1 配置同步写入 .eide/eide.yml
.\flash.ps1 node             # 编译并烧录采集节点
.\flash.ps1 gateway          # 编译并烧录网关端
.\flash.ps1 all              # 依次编译并烧录双板
```


#### 安装教程

1.  xxxx
2.  xxxx
3.  xxxx

#### 使用说明

1.  xxxx
2.  xxxx
3.  xxxx

#### 参与贡献

1.  Fork 本仓库
2.  新建 Feat_xxx 分支
3.  提交代码
4.  新建 Pull Request


#### 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
