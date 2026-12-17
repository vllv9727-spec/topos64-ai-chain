#pragma once
#include <stdint.h>

// Объявляем твои функции из kernel.cpp
void draw_rect(int x, int y, int w, int h, uint32_t c);
void draw_box(int x, int y, int w, int h, uint32_t c);
void draw_text(int x, int y, const char* s, uint32_t c, int scale);

class HolyNovaLang {
private:
    struct Var {
        char name[16];
        int64_t val;
        bool used;
    };
    Var vars[32];
    char out_lines[16][64];
    int line_count;

    // 16-цветная классическая палитра TempleOS (CGA/VGA)
    static uint32_t getPalette(int idx) {
        static const uint32_t pal[16] = {
            0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
            0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
            0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
            0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
        };
        return pal[idx & 15];
    }

    static bool strEq(const char* a, const char* b) {
        while (*a && *b) { if (*a++ != *b++) return false; }
        return *a == *b;
    }

    static void strCopy(char* dst, const char* src, int max_len) {
        int i = 0;
        while (src[i] && i < max_len - 1) { dst[i] = src[i]; i++; }
        dst[i] = '\0';
    }

    static void intToStr(int64_t v, char* buf) {
        if (v == 0) { buf[0] = '0'; buf[1] = '\0'; return; }
        int i = 0;
        bool neg = v < 0;
        if (neg) v = -v;
        char tmp[24];
        while (v > 0) { tmp[i++] = '0' + (v % 10); v /= 10; }
        int p = 0;
        if (neg) buf[p++] = '-';
        while (i > 0) buf[p++] = tmp[--i];
        buf[p] = '\0';
    }

    int64_t getVar(const char* name) {
        for (int i = 0; i < 32; i++) {
            if (vars[i].used && strEq(vars[i].name, name)) return vars[i].val;
        }
        return 0;
    }

    void setVar(const char* name, int64_t val) {
        for (int i = 0; i < 32; i++) {
            if (vars[i].used && strEq(vars[i].name, name)) { vars[i].val = val; return; }
        }
        for (int i = 0; i < 32; i++) {
            if (!vars[i].used) {
                vars[i].used = true;
                strCopy(vars[i].name, name, 16);
                vars[i].val = val;
                return;
            }
        }
    }

    const char* skipSpaces(const char* s) {
        while (*s == ' ' || *s == '\t') s++;
        return s;
    }

    int64_t parseToken(const char*& s) {
        s = skipSpaces(s);
        if ((*s >= '0' && *s <= '9') || *s == '-') {
            bool neg = false;
            if (*s == '-') { neg = true; s++; }
            int64_t res = 0;
            while (*s >= '0' && *s <= '9') { res = res * 10 + (*s - '0'); s++; }
            return neg ? -res : res;
        }
        char name[16];
        int i = 0;
        while (((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || *s == '_') && i < 15) {
            name[i++] = *s++;
        }
        name[i] = '\0';
        return getVar(name);
    }

    int64_t evalExpr(const char* s) {
        int64_t left = parseToken(s);
        s = skipSpaces(s);
        if (*s == '+') { s++; return left + parseToken(s); }
        if (*s == '-') { s++; return left - parseToken(s); }
        if (*s == '*') { s++; return left * parseToken(s); }
        if (*s == '/') { s++; int64_t r = parseToken(s); return r ? left / r : 0; }
        return left;
    }

public:
    struct GfxCmd {
        int x, y, w, h, color;
        bool active;
    };
    GfxCmd shapes[16];

    void init() {
        for (int i = 0; i < 32; i++) vars[i].used = false;
        for (int i = 0; i < 16; i++) shapes[i].active = false;
        line_count = 0;
        addOutput("HolyNova C++ Compiler/JIT Ready.");
        addOutput("Try: let x = 42; | print x * 2; | rect 50 50 80 40 4");
    }

    void addOutput(const char* text) {
        if (line_count >= 16) {
            for (int i = 1; i < 16; i++) strCopy(out_lines[i - 1], out_lines[i], 64);
            line_count = 15;
        }
        strCopy(out_lines[line_count++], text, 64);
    }

    void exec(const char* raw_cmd) {
        const char* s = skipSpaces(raw_cmd);
        if (!*s) return;

        // Команда cls
        if (s[0]=='c' && s[1]=='l' && s[2]=='s' && (s[3]=='\0' || s[3]==';' || s[3]==' ')) {
            line_count = 0;
            for (int i = 0; i < 16; i++) shapes[i].active = false;
            return;
        }

        // Команда print "текст" или print выражение
        if (s[0]=='p' && s[1]=='r' && s[2]=='i' && s[3]=='n' && s[4]=='t' && s[5]==' ') {
            s = skipSpaces(s + 6);
            if (*s == '"') {
                s++;
                char buf[64];
                int i = 0;
                while (*s && *s != '"' && i < 63) buf[i++] = *s++;
                buf[i] = '\0';
                addOutput(buf);
            } else {
                int64_t val = evalExpr(s);
                char num[32];
                intToStr(val, num);
                addOutput(num);
            }
            return;
        }

        // Команда rect x y w h color
        if (s[0]=='r' && s[1]=='e' && s[2]=='c' && s[3]=='t' && s[4]==' ') {
            s += 5;
            int x = (int)parseToken(s);
            int y = (int)parseToken(s);
            int w = (int)parseToken(s);
            int h = (int)parseToken(s);
            int c = (int)parseToken(s);
            for (int i = 0; i < 16; i++) {
                if (!shapes[i].active) {
                    shapes[i] = {x, y, w, h, c, true};
                    addOutput("OK: Shape drawn.");
                    return;
                }
            }
            return;
        }

        // Присваивание: let x = 10 или x = 10 + 5
        if (s[0]=='l' && s[1]=='e' && s[2]=='t' && s[3]==' ') s = skipSpaces(s + 4);
        char vname[16];
        int vi = 0;
        const char* p = s;
        while (((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_') && vi < 15) {
            vname[vi++] = *p++;
        }
        vname[vi] = '\0';
        p = skipSpaces(p);
        if (vi > 0 && *p == '=') {
            int64_t res = evalExpr(p + 1);
            setVar(vname, res);
            char msg[64] = "VAR ";
            int m = 4;
            for (int k = 0; vname[k]; k++) msg[m++] = vname[k];
            msg[m++] = ' '; msg[m++] = '='; msg[m++] = ' ';
            intToStr(res, msg + m);
            addOutput(msg);
            return;
        }

        addOutput("Syntax Err. Use: let x=5 | print x | rect 20 20 60 40 1");
    }

    void renderTempleUI(int W, int H, const char* input_buf, int input_len) {
        // Классический белый фон TempleOS
        draw_rect(0, 0, W, H, 0xFFFFFF);

        // Верхняя синяя системная строка TempleOS
        draw_rect(0, 0, W, 26, 0x0000AA);
        draw_text(10, 5, "TempleNovaOS 64-bit (C++) | HolyNova Ring-0 Shell", 0xFFFFFF, 2);
        draw_text(W - 190, 6, "Mem:OK  Ring:0", 0xFFFF55, 1);

        // Двойная синяя рамка вокруг рабочего пространства (как в DolDoc)
        draw_box(6, 32, W - 260, H - 40, 0x0000AA);
        draw_box(8, 34, W - 264, H - 44, 0x0000AA);

        // Правая колонка: Справочник по языку HolyNova (в стиле правой панели TempleOS)
        int sx = W - 246;
        draw_box(sx, 32, 240, H - 40, 0xAA0000);
        draw_rect(sx, 32, 240, 24, 0xAA0000);
        draw_text(sx + 10, 38, "HOLYNOVA LANGUAGE", 0xFFFFFF, 1);

        draw_text(sx + 10, 66, "Variables:", 0x0000AA, 1);
        draw_text(sx + 10, 82, " let a = 15", 0x000000, 1);
        draw_text(sx + 10, 98, " a = a * 3", 0x000000, 1);

        draw_text(sx + 10, 124, "Output:", 0x0000AA, 1);
        draw_text(sx + 10, 140, " print \"God Bless\"", 0x000000, 1);
        draw_text(sx + 10, 156, " print a + 10", 0x000000, 1);

        draw_text(sx + 10, 182, "Graphics (VGA 0-15):", 0x0000AA, 1);
        draw_text(sx + 10, 198, " rect x y w h col", 0x000000, 1);
        draw_text(sx + 10, 214, " rect 40 60 90 50 4", 0xAA0000, 1);
        draw_text(sx + 10, 230, " cls  (clear all)", 0x000000, 1);

        draw_text(sx + 10, 260, "Palette Colors:", 0x0000AA, 1);
        for (int c = 0; c < 16; c++) {
            draw_rect(sx + 10 + (c % 8) * 26, 278 + (c / 8) * 22, 20, 16, getPalette(c));
            draw_box(sx + 10 + (c % 8) * 26, 278 + (c / 8) * 22, 20, 16, 0x000000);
        }

        draw_text(sx + 10, H - 40, "[ESC] Classic BIOS UI", 0xAA0000, 1);

        // Отрисовка фигур, созданных через команду rect в языке
        for (int i = 0; i < 16; i++) {
            if (shapes[i].active) {
                draw_rect(16 + shapes[i].x, 44 + shapes[i].y, shapes[i].w, shapes[i].h, getPalette(shapes[i].color));
            }
        }

        // Вывод истории команд и результатов языка HolyNova
        int ty = 48;
        for (int i = 0; i < line_count; i++) {
            draw_text(18, ty + i * 20, out_lines[i], 0x0000AA, 2);
        }

        // Активная строка ввода кода в стиле TempleOS
        int py = ty + line_count * 20 + 8;
        if (py > H - 45) py = H - 45;
        draw_text(18, py, "C:/Home>", 0xAA0000, 2);
        draw_text(150, py, input_buf, 0x000000, 2);
        draw_rect(150 + input_len * 16, py, 12, 18, 0x0000AA); // Мигающий синий курсор
    }
};
