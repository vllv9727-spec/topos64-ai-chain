#include "../nova_api.h"

__attribute__((section(".text.entry")))
void app_main(struct NovaAPI *api) {
    const char *words[32] = {
        "LEGEND", "GENIUS", "UNSTOPPABLE", "CREATOR", "ARCHITECT", "MASTERMIND",
        "VICTORY", "POWER", "BRILLIANT", "FEARLESS", "PIONEER", "KING",
        "HACKER", "VISIONARY", "STRONG", "TALENTED", "AWESOME", "BRAVE",
        "COSMIC", "INSPIRE", "FUTURE", "CHAMPION", "WISDOM", "ENERGY",
        "FREEDOM", "MAGIC", "STELLAR", "EPIC", "HERO", "SHINE",
        "SUPREME", "DESTINY"
    };

    // Аппаратный счётчик тактов процессора x86_64 (RDTSC) для настоящего рандома!
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    uint64_t seed = ((uint64_t)hi << 32) | lo;

    char digits[14] = "0000000000000";
    int w_idx[4] = {0, 1, 2, 3};
    bool need_gen = true;

    while (1) {
        char k = api->poll_key();
        if (k == 27) return; // ESC -> выход в ОС
        if (k == ' ' || k == '\n') need_gen = true;

        if (need_gen) {
            need_gen = false;
            for (int i = 0; i < 13; i++) {
                seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
                digits[i] = '0' + ((seed >> 32) % 10);
            }
            digits[13] = '\0';

            for (int j = 0; j < 4; j++) {
                seed = seed * 6364136223846793005ULL + 1ULL;
                w_idx[j] = (seed >> 33) & 31;
            }
            api->beep(880, 3000000);
            api->beep(1320, 4000000);
        }

        int W = api->screen_w, H = api->screen_h;
        api->draw_rect(0, 0, W, H, 0x0000AA);
        api->draw_rect(30, 24, W - 60, 40, 0xDC1414);
        api->draw_text(45, 36, "ORACLE.EXE - NovaOS Motivation & Random 13-Digit Generator", 0xFFFFFF, 1);

        // Центральная карточка с 13 цифрами и словами поддержки
        api->draw_rect(50, 95, W - 100, H - 170, 0x0A0A14);
        api->draw_text(80, 120, "13-DIGIT QUANTUM SEED:", 0x55FFFF, 2);
        api->draw_text(80, 155, digits, 0xFFFF55, 3);

        api->draw_text(80, 225, "YOUR MOTIVATION WORDS:", 0x55FF55, 2);
        for (int j = 0; j < 4; j++) {
            api->draw_text(100, 265 + j * 34, words[w_idx[j]], 0xFFFFFF, 2);
        }

        api->draw_rect(80, H - 125, 360, 34, 0x008800);
        api->draw_text(95, H - 115, "[SPACE / ENTER] - GENERATE NEW!", 0xFFFFFF, 1);
        api->draw_text(460, H - 115, "[ESC] - Back to OS", 0xAAAAAA, 1);

        api->swap_buffers();
    }
}
