#ifndef NOVA_API_H
#define NOVA_API_H

#include <stdint.h>
#include <stdbool.h>

// Таблица системных вызовов ядра (Syscall Table) для внешних программ
struct NovaAPI {
    int screen_w;
    int screen_h;
    void (*draw_rect)(int x, int y, int w, int h, uint32_t color);
    void (*draw_text)(int x, int y, const char *str, uint32_t color, int scale);
    void (*swap_buffers)(void);
    void (*beep)(uint32_t freq, uint32_t loops);
    char (*poll_key)(void); // Возвращает нажатый символ или 0 (ESC = 27)
    void (*get_mouse)(int *x, int *y, bool *left);
    void (*http_get)(const char *host, char *title, char lines[8][60]);
};

typedef void (*nova_app_entry)(struct NovaAPI *api);

#endif
