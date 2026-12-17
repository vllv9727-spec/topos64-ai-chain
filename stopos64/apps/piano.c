#include "../nova_api.h"

__attribute__((section(".text.entry")))
void app_main(struct NovaAPI *api) {
    const char keys[8] = {'a', 's', 'd', 'f', 'g', 'h', 'j', 'k'};
    const char *names[8] = {"DO", "RE", "MI", "FA", "SOL", "LA", "SI", "DO2"};
    const uint32_t freqs[8] = {261, 293, 329, 349, 392, 440, 493, 523};
    int last_note = -1;

    while (1) {
        char k = api->poll_key();
        if (k == 27) return; // ESC -> выход в ОС

        if (k == '1') {
            int mel[6] = {0, 2, 4, 7, 4, 7};
            for (int m = 0; m < 6; m++) {
                last_note = mel[m];
                api->draw_rect(0, 0, api->screen_w, api->screen_h, 0x0000AA);
                api->draw_text(40, 40, "Playing Demo Melody...", 0xFFFF55, 2);
                api->swap_buffers();
                api->beep(freqs[mel[m]], 10000000);
            }
            last_note = -1;
        }

        for (int i = 0; i < 8; i++) {
            if (k == keys[i] || k == (keys[i] - 32)) {
                last_note = i;
                api->beep(freqs[i], 6000000);
            }
        }

        int W = api->screen_w, H = api->screen_h;
        api->draw_rect(0, 0, W, H, 0x0000AA);
        api->draw_rect(30, 24, W - 60, 40, 0xDC1414);
        api->draw_text(45, 36, "PIANO.EXE - NovaOS Synth | Keys: A S D F G H J K | 1: Demo | ESC: Exit", 0xFFFFFF, 1);

        // Отрисовка клавиш пианино
        int start_x = (W - 8 * 75) / 2;
        for (int i = 0; i < 8; i++) {
            int kx = start_x + i * 75;
            uint32_t col = (last_note == i) ? 0xFFFF55 : 0xFFFFFF;
            api->draw_rect(kx, 140, 68, 220, col);
            api->draw_text(kx + 20, 290, names[i], 0x000000, 1);
            char lbl[2] = {keys[i] - 32, 0};
            api->draw_text(kx + 26, 325, lbl, 0x0000AA, 2);
        }

        api->swap_buffers();
    }
}
