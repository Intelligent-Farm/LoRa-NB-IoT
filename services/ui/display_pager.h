/**
 * @file    display_pager.h
 * @brief   多角色通用表驱动 OLED 页面调度引擎接口（无硬件依赖，支持宿主机单测）
 * @note    通过统一动作枚举 display_nav_t 解耦具体硬件输入（按键/旋钮），
 *          支持任意页数、双向循环翻页、按页脏检测与自动 [x/N] 页码渲染。
 */
#ifndef SERVICES_DISPLAY_PAGER_H
#define SERVICES_DISPLAY_PAGER_H

#include <stdint.h>

/**
 * @brief  页面导航输入动作枚举（解耦按键/旋钮等具体硬件事件）
 */
typedef enum {
    DISPLAY_NAV_NONE = 0, /**< 无翻页动作 */
    DISPLAY_NAV_NEXT = 1, /**< 切换到下一页（末页循环回首页） */
    DISPLAY_NAV_PREV = 2  /**< 切换到上一页（首页循环回末页） */
} display_nav_t;

/**
 * @brief  单页显示描述符（各角色以静态数组形式注册自己的页面表）
 */
typedef struct
{
    const char *title;                    /**< 页面短标题（不含 [x/N] 页码后缀） */
    int16_t title_x;                      /**< 标题栏起始横坐标（像素） */
    uint8_t (*is_dirty)(const void *ctx); /**< 脏检查回调：返回非 0 表示需要重绘（NULL 表示不因数据变化触发） */
    void (*commit)(const void *ctx);      /**< 快照提交回调：重绘前更新已渲染快照（可为 NULL） */
    void (*render)(const void *ctx);      /**< 正文渲染回调：仅负责绘制标题栏以下区域（可为 NULL） */
} display_page_desc_t;

/**
 * @brief  页面调度器底层显示能力回调表（用于隔离 OLED 硬件并支持宿主机全模拟测试）
 */
typedef struct
{
    uint8_t (*is_error_holding)(uint8_t dismiss); /**< 查询错误横幅是否仍在驻留期（dismiss 非 0 时强制退出） */
    uint8_t (*take_force_refresh)(void);          /**< 取出并清零强制刷新标志 */
    void (*draw_page_header)(int16_t title_x, const char *title,
                             uint8_t page_index, uint8_t page_count); /**< 清屏并绘制带 [x/N] 页码的标题栏 */
    void (*flush)(void);                                              /**< 将显存缓冲推送到物理屏幕 */
} display_pager_hooks_t;

/**
 * @brief  多页 OLED 页面调度器运行时实例
 */
typedef struct
{
    const display_page_desc_t *pages; /**< 静态页面描述符表指针 */
    uint8_t page_count;               /**< 注册总页数 */
    uint8_t current_page;             /**< 当前激活页索引（0 ~ page_count - 1） */
    uint8_t last_page;                /**< 上次已渲染页索引 */
    uint8_t first_call;               /**< 首次渲染标志（1：强制首次重绘） */
} display_pager_t;

/**
 * @brief  初始化页面调度器实例并绑定静态页面表与默认首页
 * @param[out] pager        调度器实例指针
 * @param[in]  pages        静态页面描述符数组指针
 * @param[in]  page_count   页面总数（须 >= 1）
 * @param[in]  initial_page 初始首页索引（越界时自动归零）
 */
void display_pager_init(display_pager_t *pager,
                        const display_page_desc_t *pages,
                        uint8_t page_count,
                        uint8_t initial_page);

/**
 * @brief  推进一次页面调度：处理翻页导航、错误驻留协调、脏检测、快照提交、标题栏与正文渲染
 * @param[in,out] pager 调度器实例指针
 * @param[in]     ctx   角色业务上下文指针（透传给各页的 is_dirty / commit / render 回调）
 * @param[in]     nav   本次轮询的导航动作（无动作/下一页/上一页）
 * @param[in]     hooks 底层显示能力回调表指针
 * @retval 1 本次执行了重绘并已刷新显存
 * @retval 0 处于错误驻留、参数无效或页面数据未变化，跳过本次重绘
 */
uint8_t display_pager_update(display_pager_t *pager,
                             const void *ctx,
                             display_nav_t nav,
                             const display_pager_hooks_t *hooks);

/**
 * @brief  直接跳转到指定页索引（下次 display_pager_update 时自动触发重绘）
 * @param[in,out] pager       调度器实例指针
 * @param[in]     target_page 目标页索引（超出范围时忽略）
 */
void display_pager_jump(display_pager_t *pager, uint8_t target_page);

/**
 * @brief  查询调度器当前激活的页面索引
 * @param[in] pager 调度器实例指针
 * @return 当前页索引（指针为空时返回 0）
 */
uint8_t display_pager_current(const display_pager_t *pager);

#endif /* SERVICES_DISPLAY_PAGER_H */
