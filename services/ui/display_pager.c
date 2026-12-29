/**
 * @file    display_pager.c
 * @brief   多角色通用表驱动 OLED 页面调度引擎实现（纯 C99，无硬件依赖）
 */
#include "display_pager.h"
#include <stddef.h>

void display_pager_init(display_pager_t *pager,
                        const display_page_desc_t *pages,
                        uint8_t page_count,
                        uint8_t initial_page)
{
    if (pager == NULL)
    {
        return;
    }

    pager->pages = pages;
    pager->page_count = page_count;
    if (pages == NULL || page_count == 0U)
    {
        pager->current_page = 0U;
        pager->last_page = 0U;
        pager->first_call = 0U;
        return;
    }

    pager->current_page = (initial_page < page_count) ? initial_page : 0U;
    pager->last_page = pager->current_page;
    pager->first_call = 1U;
}

uint8_t display_pager_update(display_pager_t *pager,
                             const void *ctx,
                             display_nav_t nav,
                             const display_pager_hooks_t *hooks)
{
    const display_page_desc_t *page;
    uint8_t nav_switched = 0U;
    uint8_t need_refresh = 0U;
    uint8_t force_refresh = 0U;

    if (pager == NULL || pager->pages == NULL || pager->page_count == 0U || hooks == NULL)
    {
        return 0U;
    }

    if (pager->current_page >= pager->page_count)
    {
        pager->current_page = 0U;
    }

    if (nav == DISPLAY_NAV_NEXT)
    {
        pager->current_page = (uint8_t)((pager->current_page + 1U) % pager->page_count);
        nav_switched = 1U;
    }
    else if (nav == DISPLAY_NAV_PREV)
    {
        pager->current_page = (pager->current_page == 0U)
                                  ? (uint8_t)(pager->page_count - 1U)
                                  : (uint8_t)(pager->current_page - 1U);
        nav_switched = 1U;
    }

    if (hooks->is_error_holding != NULL && hooks->is_error_holding(nav_switched) != 0U)
    {
        return 0U;
    }

    if (hooks->take_force_refresh != NULL)
    {
        force_refresh = hooks->take_force_refresh();
    }

    page = &pager->pages[pager->current_page];

    if (pager->first_call != 0U || force_refresh != 0U || pager->current_page != pager->last_page)
    {
        need_refresh = 1U;
    }
    else if (page->is_dirty != NULL && page->is_dirty(ctx) != 0U)
    {
        need_refresh = 1U;
    }

    if (need_refresh == 0U)
    {
        return 0U;
    }

    pager->first_call = 0U;
    pager->last_page = pager->current_page;

    if (page->commit != NULL)
    {
        page->commit(ctx);
    }

    if (hooks->draw_page_header != NULL)
    {
        hooks->draw_page_header(page->title_x, page->title, pager->current_page, pager->page_count);
    }

    if (page->render != NULL)
    {
        page->render(ctx);
    }

    if (hooks->flush != NULL)
    {
        hooks->flush();
    }

    return 1U;
}

void display_pager_jump(display_pager_t *pager, uint8_t target_page)
{
    if (pager == NULL || pager->pages == NULL || target_page >= pager->page_count)
    {
        return;
    }
    pager->current_page = target_page;
}

uint8_t display_pager_current(const display_pager_t *pager)
{
    if (pager == NULL)
    {
        return 0U;
    }
    return pager->current_page;
}
