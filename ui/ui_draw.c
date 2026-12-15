// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

void ui_draw(const ui_t *u, band_t *b, uint32_t now_ms) {
    const dc_t d = {u, b, &themes[u->set.theme], &fontsets[u->set.font], now_ms};
    gfx_rect(b, 0, 0, LCD_W, LCD_H, d.t->bg);
    if (u->screen == SCR_CHARGE) scr_charge(&d); // şarjda ölçüme hiç bakılmaz
    else if (u->screen == SCR_MENU) scr_menu(&d);
    else if (u->screen == SCR_INFO) scr_info(&d);
    else if (u->have && u->r.mode == MD_LIVE) scr_live(&d);
    else if (u->screen == SCR_GRAPH || u->set.view == VIEW_GRAPH) scr_graph(&d);
    else if (u->set.view == VIEW_LIST) scr_list(&d);
    else if (u->set.view == VIEW_BIG) scr_big(&d);
    else scr_main(&d);
}
