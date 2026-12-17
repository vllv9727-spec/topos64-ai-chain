#include "nova_api.h"

// Встраиваем скомпилированные внешние бинарники в образ
extern uint8_t _binary_apps_snake_bin_start[];
extern uint8_t _binary_apps_snake_bin_end[];
extern uint8_t _binary_apps_chrome_bin_start[];
extern uint8_t _binary_apps_chrome_bin_end[];
extern uint8_t _binary_apps_piano_bin_start[]; extern uint8_t _binary_apps_piano_bin_end[];
extern uint8_t _binary_apps_oracle_bin_start[]; extern uint8_t _binary_apps_oracle_bin_end[];

uint8_t app_ram[65536] __attribute__((aligned(4096)));

char sys_poll_key(void) {
    static bool sh = false;
    static const char a[60] = {
        0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
        0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' ',0
    };
    static const char s[60] = {
        0,27,'!','@','#','$','%','^','&','*','(',')','_','+','\b','\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
        0,'A','S','D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V','B','N','M','<','>','?',0,'*',0,' ',0
    };
    uint8_t st = inb(0x64);
    if ((st & 1) && !(st & 0x20)) {
        uint8_t sc = inb(0x60);
        if (sc == 0x2A || sc == 0x36) { sh = true; return 0; }
        if (sc == 0xAA || sc == 0xB6) { sh = false; return 0; }
        if (sc == 0x01) return 27;
        if (sc < 60) return sh ? s[sc] : a[sc];
    }
    return 0;
}

void sys_get_mouse(int *x, int *y, bool *left) {
    static uint8_t cyc = 0, pkt[3];
    uint8_t st = inb(0x64);
    if ((st & 1) && (st & 0x20)) {
        pkt[cyc++] = inb(0x60);
        if (cyc == 3) {
            cyc = 0;
            if (!(pkt[0] & 0xC0)) {
                mouse_x += (int)pkt[1] - ((pkt[0] & 0x10) ? 256 : 0);
                mouse_y -= (int)pkt[2] - ((pkt[0] & 0x20) ? 256 : 0);
                if (mouse_x < 0) mouse_x = 0; if (mouse_y < 0) mouse_y = 0;
                if (mouse_x >= (int)fb->width - 12) mouse_x = fb->width - 12;
                if (mouse_y >= (int)fb->height - 12) mouse_y = fb->height - 12;
                mouse_left = (pkt[0] & 1);
            }
        }
    }
    *x = mouse_x; *y = mouse_y; *left = mouse_left;
}

bool exec_external_app(const char *name) {
    struct NovaAPI api = { fb->width, fb->height, draw_rect, draw_text, swap_buffers, beep, sys_poll_key, sys_get_mouse, net_browse_url };
    if (k_strcmp(name, "ORACLE.EXE") == 0) { oracle_main(&api); return true; }
    if (k_strcmp(name, "PIANO.EXE") == 0)  { piano_main(&api);  return true; }
    if (k_strcmp(name, "SNAKE.EXE") == 0)  { snake_main(&api);  return true; }
    return false;
}
