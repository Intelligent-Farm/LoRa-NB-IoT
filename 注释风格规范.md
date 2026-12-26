# 项目注释风格规范（Doxygen 官方标准版）

## 概述

本文档定义 `LoRa-NB-IoT` 固件工程统一的代码注释风格规范，全面对齐 **Doxygen 官方文档标准**，旨在提升代码可读性、可维护性，并保证 `doxygen Doxyfile` 严格校验下达到**函数级 0 警告**。

- 官方代码注释指南：<https://www.doxygen.nl/manual/docblocks.html>
- 官方标签语法参考：<https://www.doxygen.nl/manual/commands.html>
- 官方模块分组指南：<https://www.doxygen.nl/manual/grouping.html>

---

## 1. 文件头注释

每个自研源文件（`.c` / `.h`，第三方库与自动生成字库除外）开头必须包含 Doxygen 文件头注释：

- **必填**：`@file`、`@brief`
- **可选**：`@note`、`@author`、`@date`、`@version`（默认保持精简，修订历史由 Git 管理）
- `@file` 必须与当前文件名一致，**严禁保留 ST 官方模板路径**（如 `Project/STM32F10x_StdPeriph_Template/...`）

```c
/**
 * @file    sht30.h
 * @brief   SHT30 温湿度传感器驱动接口声明
 */
```

---

## 2. 函数注释

所有函数（包括公共 API 和 `static` 内部函数）均须编写 Doxygen 风格注释（`/** ... */`）。

### 2.1 单一真相原则（严禁 `.h` 与 `.c` 重复写两遍）

| 函数类型 | Doxygen 注释位置 | 说明 |
|---|---|---|
| **公共 API（非 `static`）** | **只写在 `.h` 声明处** | 供调用方查阅并生成 API 文档；`.c` 实现处不再重复写 `@param`/`@retval`，否则 Doxygen 合并会产生重复文档警告 |
| **无头文件声明的入口函数**（如 `main`、中断服务函数） | 写在 `.c` 定义处 | 直接归属对应源文件 |
| **内部 `static` 函数** | 写在 `.c` 定义处 | 说明内部辅助逻辑与边界条件 |

### 2.2 参数 `@param` 规则

1. 参数名必须与函数签名中的形参名**完全一致**。
2. 推荐标注数据流方向：
   - `@param[in]`：只读输入参数
   - `@param[out]`：输出参数（通过指针回写）
   - `@param[in,out]`：既读又写的参数
3. **无参函数 `(void)` 直接省略 `@param`**，严禁写 `@param 无` 或 `@param None`（Doxygen 会将其判为“形参列表不存在该参数”而报警告）。

### 2.3 返回值 `@return` / `@retval` 规则

1. **一般性返回值**（数值、长度、指针、布尔值）使用 `@return` 描述整体含义。
2. **离散状态码 / 错误码**使用 `@retval <具体值> <说明>`，**每个返回值单独占一行 `@retval`**，以便 Doxygen 渲染为清晰的返回值对照表。
3. **`void` 返回值函数直接省略 `@return` / `@retval`**，严禁写 `@retval 无` 或 `@retval None`。

### 2.4 可选补充标签

- `@note`：使用前提、线程/中断安全性说明（例如“不可在中断中调用”）
- `@warning`：阻塞耗时、硬件副作用或危险操作提示
- `@pre` / `@post`：调用前置条件与后置状态

### 2.5 标准示例

#### 示例 A：无参、无返回值函数（省略 `@param` 与 `@retval`）
```c
/**
 * @brief  初始化系统公共外设（时钟、延时、串口日志、看门狗）
 * @note   必须在进入业务主循环前调用一次
 */
void system_common_init(void);
```

#### 示例 B：带离散错误码的多参数函数（`@param[out]` + 逐行 `@retval`）
```c
/**
 * @brief  执行一次温湿度测量并换算为工程单位
 * @param[out] temp_celsius 温度输出指针（单位：摄氏度）
 * @param[out] humi_percent 湿度输出指针（单位：百分比 %RH）
 * @retval SHT30_EOK      测量成功
 * @retval SHT30_EPARAM   输出指针为空
 * @retval SHT30_ECRC     CRC 校验失败
 * @retval SHT30_ETIMEOUT I2C 通信超时
 */
uint8_t sht30_measure(float *temp_celsius, float *humi_percent);
```

#### 示例 C：一般性数值返回函数（`@param[in]` + `@return`）
```c
/**
 * @brief  将传感器数据结构体序列化为 JSON 字符串
 * @param[in]  data 待打包的传感器数据指针
 * @param[out] buf  JSON 输出缓冲区
 * @param[in]  size 输出缓冲区总字节数
 * @return 实际写入的字节数（不含末尾 NUL）；参数非法或缓冲不足时返回 0
 */
uint16_t pack_json(const sensor_data_t *data, char *buf, uint16_t size);
```

---

## 3. 宏定义、枚举与结构体注释

> **关键规则**：Doxygen 只收录 `/** ... */`、`/**< ... */`、`///`、`///<`；普通 `/* ... */` 不会被提取到 API 文档中。

### 3.1 宏定义
```c
#define SHT30_I2C_ADDR 0x44U /**< SHT30 默认 7 位 I2C 地址 */

/**
 * @brief  SHT30 高重复性测量命令
 * @note   测量耗时约 15 ms，精度最高
 */
#define SHT30_CMD_MEAS_HIGH_REP 0x2C06U
```

### 3.2 枚举定义
```c
/**
 * @brief  BH1750 光照测量模式
 */
typedef enum
{
    BH1750_MODE_CONT_H_RES = 0, /**< 连续高分辨率模式（1 lx，120 ms） */
    BH1750_MODE_CONT_H_RES2,    /**< 连续高分辨率模式 2（0.5 lx，120 ms） */
    BH1750_MODE_CONT_L_RES      /**< 连续低分辨率模式（4 lx，16 ms） */
} bh1750_mode_t;
```

### 3.3 结构体定义
```c
/**
 * @brief  传感器采集数据包
 */
typedef struct
{
    float temp;     /**< 环境温度（℃） */
    float air_humi; /**< 空气相对湿度（%RH） */
    float soil_humi;/**< 土壤湿度（%） */
    float light;    /**< 光照强度（lux） */
    float ph;       /**< 土壤 pH 值 */
    uint16_t co2;   /**< CO2 浓度（ppm） */
    uint32_t time;  /**< Unix 时间戳（秒） */
} sensor_data_t;
```

---

## 4. 变量注释

### 4.1 文件作用域变量（全局 `g_` / 模块静态 `s_`）
```c
static uint16_t s_sht30_meas_cmd = SHT30_CMD_MEAS_HIGH_REP; /**< 当前测量模式命令 */
```

### 4.2 函数内局部变量
函数内部实现细节使用普通 C 注释（不加双星号，避免污染 API 文档）：
```c
uint8_t ret;       /* 传感器通信返回值 */
float temperature; /* 原始换算温度值 */
```

---

## 5. 代码块注释与防坑规则

### 5.1 节标题与步骤注释
```c
/* ==================== 内部辅助函数 ==================== */

/* 等待传感器上电稳定 */
delay_ms(10);
```

### 5.2 反斜杠转义规则（防 Doxygen 误解析）
Doxygen 同时把 `\` 和 `@` 识别为命令前缀。在 `/** ... */` 内提及 `\r`、`\n`、`\0` 等转义序列时，必须使用反引号包裹或双反斜杠转义：
```c
/**
 * @brief  提取以 `\r\n` 结尾的一行 AT 响应
 */
```

### 5.3 严禁“悬空文档块”
若注释掉某个废弃函数，必须同步移除或普通化其上方的 `/** ... */`，否则 Doxygen 会把该注释误挂载到紧随其后的变量或函数上。

### 5.4 待办与缺陷标记
- 正式文档中需跟踪的项可使用 Doxygen 标签：`@todo`、`@bug`、`@warning`
- 临时调试注释使用 `// TODO:`、`// FIXME:`，合并/发布前应清理

---

## 6. 格式、编码与语言规范

- **文件编码与行尾**：UTF-8（无 BOM），LF 行尾（由 `.editorconfig` 与 `.gitattributes` 约束）
- **缩进与排版**：4 空格缩进，禁用 Tab，星号 `*` 纵向对齐（由 `.clang-format` 约束）
- **注释语言**：正文统一使用中文，专有名词、寄存器名、协议字段与代码标识符保持英文原样

---

## 7. 文档生成与提交前检查清单

### 7.1 生成与严格检查
```bash
doxygen Doxyfile
```
开启 `EXTRACT_ALL = NO`、`EXTRACT_STATIC = YES`、`WARN_IF_UNDOCUMENTED = YES`、`WARN_NO_PARAMDOC = YES` 检查时，自研函数应做到 **0 警告**。

### 7.2 提交前自检
- [ ] 每个 `.c` / `.h` 均有准确的文件头 `@file` 与 `@brief`
- [ ] 所有公共 API（`.h`）与 `static` 函数（`.c`）均有完整 Doxygen 注释，且 `.h`/`.c` 不重复
- [ ] `@param` 名称与函数签名 100% 一致；`(void)` 不写 `@param`
- [ ] `void` 函数不写 `@return` / `@retval`；多错误码逐行使用 `@retval`
- [ ] 枚举、结构体字段及对外宏使用 `/**< ... */` 行尾文档注释
- [ ] 注释正文中的 `\r` / `\n` 已用反引号或 `\\` 转义，无悬空文档块
- [ ] 格式与编码符合 `.clang-format`（UTF-8 / LF / 4 空格）
