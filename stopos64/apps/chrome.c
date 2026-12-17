#include "../nova_api.h"

__attribute__((section(".text.entry")))
void app_main(struct NovaAPI *api) {
    char url[40] = "info.cern.ch";
    int ulen = 12;
    char title[64] = "NovaChrome Standalone v1.0";
    char lines[8][60] = {
        "External binary loaded from NOVAFS (/bin/CHROME.EXE)!",
        "Type any domain or click bookmarks below:",
        "1. info.cern.ch",
        "2. example.com",
        "Press ESC to close app and return to BIOS Shell.",
        "", "", ""
    };

    bool prev_l = false;
    while (1) {
        char k = api->poll_key();
        if (k == 27) return; // ESC -> выход в ядро!
        if (k == '\n') {
            api->http_get(url, title, lines);
        } else if (k == '\b' && ulen > 0) {
            url[--ulen] = '\0';
        } else if (k >= 33 && k <= 126 && ulen < 35) {
            url[ulen++] = k; url[ulen] = '\0';
        }

        int mx, my; bool ml;
        api->get_mouse(&mx, &my, &ml);
        int W = api->screen_w, H = api->screen_h;

        if (ml && !prev_l) {
            // Кнопка закрытия [X]
            if (my >= 12 && my <= 36 && mx >= W - 52 && mx <= W - 16) return;
            // Кнопка [GO]
            if (my >= 48 && my <= 74 && mx >= 24 && mx <= 74) api->http_get(url, title, lines);
            // Закладка info.cern.ch
            if (my >= 48 && my <= 74 && mx >= W - 290 && mx <= W - 155) {
                const char *u = "info.cern.ch";
                for (ulen = 0; u[ulen]; ulen++) url[ulen] = u[ulen];
                url[ulen] = 0;
                api->http_get(url, title, lines);
            }
            // Закладка example.com
            if (my >= 48 && my <= 74 && mx >= W - 145 && mx <= W - 20) {
                const char *u = "example.com";
                for (ulen = 0; u[ulen]; ulen++) url[ulen] = u[ulen];
                url[ulen] = 0;
                api->http_get(url, title, lines);
            }
        }
        prev_l = ml;

        // Отрисовка окна браузера
        api->draw_rect(0, 0, W, H, 0x202124);
        api->draw_rect(12, 8, 220, 32, 0xFFFFFF);
        api->draw_text(22, 16, "NovaChrome.exe", 0x000000, 1);
        api->draw_rect(W - 52, 12, 36, 24, 0xDC1414);
        api->draw_text(W - 40, 18, "X", 0xFFFFFF, 1);

        api->draw_rect(12, 40, W - 24, 42, 0xF1F3F4);
        api->draw_rect(24, 48, 50, 26, 0x0000AA);
        api->draw_text(36, 55, "GO", 0xFFFFFF, 1);

        api->draw_rect(84, 48, W - 390, 26, 0xFFFFFF);
        api->draw_text(94, 54, url, 0x000000, 2);

        api->draw_rect(W - 290, 48, 135, 26, 0x555555);
        api->draw_text(W - 280, 55, "info.cern.ch", 0xFFFFFF, 1);
        api->draw_rect(W - 145, 48, 125, 26, 0x555555);
        api->draw_text(W - 135, 55, "example.com", 0xFFFFFF, 1);

        api->draw_rect(12, 82, W - 24, H - 96, 0xFFFFFF);
        api->draw_text(28, 98, title, 0x0000AA, 2);
        for (int r = 0; r < 8; r++)
            api->draw_text(28, 136 + r * 24, lines[r], 0x000000, 2);

        // Курсор мыши
        api->draw_rect(mx, my, 10, 10, 0xDC1414);
        api->swap_buffers();
    }
}
