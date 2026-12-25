# 基于LoRa和NB-IoT的一体化农业检测系统

#### 介绍
这是一个基于STM32F103C8T6开发的农业检测项目。各个节点之间通过LoRa模块通信，终端将收集到的数据通过NB-IoT发送到云服务器

#### 项目与答辩参考

[项目总结与答辩参考](项目总结与答辩参考.md)：架构、技术栈、硬件引脚、传感器原理、通信协议、运行流程、实现边界及答辩问答。

#### 软件架构

固件采用“公共内核 + 按角色拆分应用”的分层结构：

```text
LoRa-NB-IoT/
├── common/         # 多角色共用底层（Driver、OLED/按键/蜂鸣器/LED、LoRa驱动与传输、协议编解码、显示与系统初始化）
├── apps/
│   ├── node/       # 采集节点（DEVICE_NODE）：main_node.c、传感器采集与5路传感器驱动、节点下行控制
│   ├── gateway/    # 网关端（DEVICE_GATEWAY）：main_gateway.c、NB-IoT驱动与传输、网关状态与下行转发
│   └── actuator/   # 执行器节点（DEVICE_ACTUATOR，预留骨架）：待第三块板卡到位后接入定向LoRa控制
├── Examples/       # 独立参考例程（默认不参与固件编译）
└── flash.ps1       # 一键编译与双 ST-Link 序列号自动烧录脚本
```

常用构建与烧录命令（PowerShell）：

```powershell
.\flash.ps1 all -BuildOnly   # 仅编译 node 与 gateway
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
