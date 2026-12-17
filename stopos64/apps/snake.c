#include "../nova_api.h"

__attribute__((section(".text.entry")))
void app_main(struct NovaAPI *api) {
    int sx[128], sy[128];
    int len = 4;
    for (int i = 0; i < len; i++) { sx[i] = 15 - i; sy[i] = 10; }

    int dx = 1, dy = 0;
    int food_x = 22, food_y = 12;
    int score = 0;
    uint32_t rng = 12345;
    bool game_over = false;

    while (1) {
        char k = api->poll_key();
        if (k == 27) return; // ESC -> выход обратно в ОС!
        if (!game_over) {
            if ((k == 'w' || k == 'W') && dy == 0) { dx = 0; dy = -1; }
            if ((k == 's' || k == 'S') && dy == 0) { dx = 0; dy = 1; }
            if ((k == 'a' || k == 'A') && dx == 0) { dx = -1; dy = 0; }
            if ((k == 'd' || k == 'D') && dx == 0) { dx = 1; dy = 0; }
        } else if (k == 'r' || k == 'R') {
            len = 4; dx = 1; dy = 0; score = 0; game_over = false;
            for (int i = 0; i < len; i++) { sx[i] = 15 - i; sy[i] = 10; }
        }

        if (!game_over) {
            for (int i = len - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
            sx[0] += dx; sy[0] += dy;

            if (sx[0] < 1 || sx[0] >= 38 || sy[0] < 3 || sy[0] >= 26) {
                game_over = true; api->beep(220, 15000000);
            }
            for (int i = 1; i < len; i++)
                if (sx[0] == sx[i] && sy[0] == sy[i]) { game_over = true; api->beep(220, 15000000); }

            if (sx[0] == food_x && sy[0] == food_y) {
                if (len < 120) len++;
                score += 10;
                api->beep(1200, 4000000);
                rng = rng * 1664525 + 1013904223;
                food_x = 2 + (rng % 35);
                food_y = 4 + ((rng >> 8) % 21);
            }
        }

        // Отрисовка окна игры через системные вызовы ядра
        api->draw_rect(0, 0, api->screen_w, api->screen_h, 0x0000AA);
        api->draw_rect(16, 12, 768, 36, 0xDC1414);
        api->draw_text(28, 22, "SNAKE.EXE (External User App) | WASD Move | ESC Exit", 0xFFFFFF, 1);

        // Игровое поле
        api->draw_rect(16, 56, 768, 480, 0x0A0A12);
        api->draw_rect(food_x * 20, food_y * 20, 18, 18, 0xFF3333); // Еда
        for (int i = 0; i < len; i++)
            api->draw_rect(sx[i] * 20, sy[i] * 20, 18, 18, i == 0 ? 0xFFFF55 : 0x55FF55);

        if (game_over) {
            api->draw_rect(220, 220, 360, 100, 0xAA0000);
            api->draw_text(260, 245, "GAME OVER! Press R to Restart", 0xFFFFFF, 1);
            api->draw_text(285, 275, "or ESC to return to OS", 0xFFFF55, 1);
        }

        api->swap_buffers();
        for (volatile uint32_t d = 0; d < 18000000; d++); // Скорость игры
    }
}
