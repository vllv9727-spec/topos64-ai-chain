#pragma once
#include <stdint.h>
void draw_rect(int x, int y, int w, int h, uint32_t c);
void draw_box(int x, int y, int w, int h, uint32_t c);
void draw_text(int x, int y, const char* s, uint32_t c, int scale);

class OperaBrowserUI {
public:
    static void render(int lx, int ly, int split_x, int top_y, int bot_y,
                       const char* url_buf, int url_len,
                       const char* web_title, char html_view[8][60],
                       const char* net_status_line) {
        int w = split_x - 42;
        int h = bot_y - top_y - 6;

        // Тёмный фон в стиле Opera GX
        draw_rect(lx - 4, ly - 4, w, h, 0x18181F);

        // Левая фирменная боковая панель Opera (Sidebar)
        draw_rect(lx - 4, ly - 4, 34, h, 0x121217);
        draw_rect(lx + 29, ly - 4, 2, h, 0xFA1E4E); // Красная неоновая полоса Opera
        draw_rect(lx + 2, ly + 4, 22, 22, 0xFA1E4E);
        draw_text(lx + 8, ly + 8, "O", 0xFFFFFF, 2);

        int bx = lx + 36;
        int bw = w - 44;

        // Верхняя панель вкладок (Chromium / Opera Tab Bar)
        draw_rect(bx, ly - 2, 160, 24, 0x252532);
        draw_rect(bx, ly - 2, 160, 2, 0xFA1E4E);
        draw_text(bx + 8, ly + 4, "Opera GX Tab", 0xFFFFFF, 1);

        // Закруглённая адресная строка (Omnibox)
        draw_rect(bx, ly + 24, bw, 28, 0x252532);
        draw_box(bx, ly + 24, bw, 28, 0xFA1E4E);
        draw_text(bx + 8, ly + 31, "https://", 0xFA1E4E, 1);
        draw_text(bx + 76, ly + 28, url_buf, 0xFFFFFF, 2);
        draw_rect(bx + 76 + url_len * 16, ly + 28, 10, 18, 0xFA1E4E);

        // Панель закладок (Speed Dial / Быстрый доступ)
        draw_rect(bx, ly + 56, 95, 24, 0xFA1E4E);
        draw_text(bx + 12, ly + 62, "[ GO ]", 0xFFFFFF, 1);

        draw_rect(bx + 102, ly + 56, 130, 24, 0x2A2A38);
        draw_text(bx + 110, ly + 62, "info.cern.ch", 0x00E5FF, 1);

        draw_rect(bx + 238, ly + 56, 155, 24, 0x2A2A38);
        draw_text(bx + 246, ly + 62, "ru.wikipedia.org", 0x00E5FF, 1);

        // Область просмотра страницы (Viewport)
        draw_rect(bx, ly + 86, bw, h - 118, 0x20202A);
        draw_text(bx + 12, ly + 94, web_title, 0xFA1E4E, 2);
        draw_rect(bx + 12, ly + 114, bw - 24, 1, 0x3A3A4A);

        for (int r = 0; r < 8; r++) {
            draw_text(bx + 12, ly + 122 + r * 18, html_view[r], 0xE0E0E8, 1);
        }

        // Строка состояния внизу
        draw_text(bx + 6, bot_y - 24, net_status_line, 0x888899, 1);
    }
};
