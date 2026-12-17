#include "base.h"
#include "nova_api.h"
#define app_main oracle_main
#include "apps/oracle.c"
#undef app_main
#define app_main piano_main
#include "apps/piano.c"
#undef app_main
#define app_main snake_main
#include "apps/snake.c"
#undef app_main

#include "net.h"
#include "ata.h"
#include "opera_ui.h"
#include "temple_os.h"
HolyNovaLang holy;
bool temple_mode = true;

__attribute__((used, section(".limine_requests")))
extern "C" volatile LIMINE_BASE_REVISION(2);

__attribute__((used, section(".limine_requests")))
__attribute__((used, section(".limine_requests"))) static volatile struct limine_kernel_address_request kaddr_req = { .id = LIMINE_KERNEL_ADDRESS_REQUEST, .revision = 0 };
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST,
    .revision = 0
};

struct limine_framebuffer *fb;
uint32_t backbuffer[1920 * 1080];

#define COL_BG     0xAAAAAA
#define COL_BLUE   0x0000AA
#define COL_CYAN   0x00AAAA
#define COL_WHITE  0xFFFFFF
#define COL_YELLOW 0xFFFF55
#define COL_BLACK  0x000000
#define COL_DARK   0x555555

int mouse_x = 400, mouse_y = 300;
bool mouse_left = false, prev_left = false;
int active_tab = 0, sel_item = 0; bool edit_mode = false;

char net_status_line[64] = "Internet Ready! Type URL or click bookmark";
char web_title[64] = "NovaChrome v1.0 (Real Internet)"; char url_buf[48] = "info.cern.ch"; int url_len = 12;
char html_view[8][60]    = {
    "1. Start server on Linux Mint:",
    "   python3 -m http.server 8080",
    "2. Click [Load HTTP :8080] above.",
    "", "", "", ""
};

#define MAX_FILES 16
struct NovaFile {
    char dir[16];     // Папка: "/", "/home", "/sys", "/bin"
    char name[24];    // Имя файла или подпапки
    char content[128];
    bool is_dir;
    bool used;
};

struct NovaFile files[MAX_FILES] = {
    {"/",     "home",       "User home directory", true, true},
    {"/",     "sys",        "Kernel & hardware configs", true, true},
    {"/",     "bin",        "Executable binaries (.exe)", true, true},
    {"/",     "README.TXT", "NovaOS v0.7 Linux-style Midnight Explorer!", false, true},
    {"/home", "NOTES.TXT",  "My personal notes stored on ATA HDD.", false, true},
    {"/home", "TODO.TXT",   "1. Test Explorer 2. Browse Web 3. Build OS", false, true},
    {"/sys",  "KERNEL.CFG", "ARCH=x86_64; RING=0; FS=NOVAFS; HDD=0x1F0", false, true},
    {"/sys",  "NET.CONF",   "NIC=RTL8139; IP=10.0.2.15; GW=10.0.2.2", false, true},
    {"/bin",  "HELLO.EXE",  "[PE64 Binary] Native Ring-0 executable.", false, true},
    {"/bin",  "SNAKE.EXE",   "[PE64 Binary] PC Speaker sound utility.", false, true}
};

char cur_dir[16] = "/";
int sel_file = 0;

void disk_save_fs(void) {
    uint8_t sec[512];
    k_memset(sec, 0, 512);
    sec[0] = 'N'; sec[1] = 'V'; sec[2] = '0'; sec[3] = '7';
    ata_write_sector(1, sec);
    for (int i = 0; i < MAX_FILES; i++) {
        k_memset(sec, 0, 512);
        k_memcpy(sec, &files[i], sizeof(struct NovaFile));
        ata_write_sector(2 + i, sec);
    }
}

bool disk_load_fs(void) {
    uint8_t sec[512];
    ata_read_sector(1, sec);
    if (sec[0] != 'N' || sec[1] != 'V' || sec[2] != '0' || sec[3] != '7') return false;
    for (int i = 0; i < MAX_FILES; i++) {
        ata_read_sector(2 + i, sec);
        k_memcpy(&files[i], sec, sizeof(struct NovaFile));
    }
    return true;
}

void fs_write(const char *name, const char *text) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && !files[i].is_dir && k_strcmp(files[i].dir, cur_dir) == 0 && k_strcmp(files[i].name, name) == 0) {
            k_strcpy(files[i].content, text); disk_save_fs(); return;
        }
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = true; files[i].is_dir = false;
            k_strcpy(files[i].dir, cur_dir);
            k_strcpy(files[i].name, name);
            k_strcpy(files[i].content, text);
            disk_save_fs(); return;
        }
    }
}

void draw_rect(int x, int y, int w, int h, uint32_t color) {
    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        if (py < 0 || py >= (int)fb->height) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px >= 0 && px < (int)fb->width) backbuffer[py * fb->width + px] = color;
        }
    }
}
void draw_box(int x, int y, int w, int h, uint32_t col) {
    draw_rect(x, y, w, 2, col); draw_rect(x, y + h - 2, w, 2, col);
    draw_rect(x, y, 2, h, col); draw_rect(x + w - 2, y, 2, h, col);
}
void swap_buffers(void) {
    uint64_t *p = (uint64_t *)fb->address, *s = (uint64_t *)backbuffer;
    size_t n = (fb->height * fb->width) / 2;
    for (size_t i = 0; i < n; i++) p[i] = s[i];
}
void draw_char(int x, int y, char c, uint32_t color, int scale) {
    if (c < 32 || c > 126) c = '?';
    const uint8_t *g = font8x8[c - 32];
    for (int r = 0; r < 8; r++)
        for (int cl = 0; cl < 8; cl++)
            if (g[r] & (1 << cl)) draw_rect(x + cl * scale, y + r * scale, scale, scale, color);
}
void draw_text(int x, int y, const char *str, uint32_t color, int scale) {
    for (size_t i = 0; str[i]; i++) draw_char(x + i * 8 * scale, y, str[i], color, scale);
}

void mouse_wait(uint8_t t) {
    uint32_t c = 100000;
    if (t == 0) { while (c--) if (inb(0x64) & 1) return; }
    else { while (c--) if (!(inb(0x64) & 2)) return; }
}
void mouse_write(uint8_t v) { mouse_wait(1); outb(0x64, 0xD4); mouse_wait(1); outb(0x60, v); }
uint8_t mouse_read(void) { mouse_wait(0); return inb(0x60); }
void mouse_init(void) {
    mouse_wait(1); outb(0x64, 0xA8); mouse_wait(1); outb(0x64, 0x20);
    uint8_t st = mouse_read() | 2;
    mouse_wait(1); outb(0x64, 0x60); mouse_wait(1); outb(0x60, st);
    mouse_write(0xF6); mouse_read(); mouse_write(0xF4); mouse_read();
}
void draw_cursor(int x, int y) {
    static const uint8_t cur[12][8] = {
        {1,0,0,0,0,0,0,0},{1,1,0,0,0,0,0,0},{1,2,1,0,0,0,0,0},{1,2,2,1,0,0,0,0},
        {1,2,2,2,1,0,0,0},{1,2,2,2,2,1,0,0},{1,2,2,2,2,2,1,0},{1,2,2,2,2,2,2,1},
        {1,2,2,2,1,1,1,0},{1,2,1,2,1,0,0,0},{1,0,0,1,2,1,0,0},{0,0,0,0,1,1,0,0}
    };
    for (int r = 0; r < 12; r++)
        for (int c = 0; c < 8; c++) {
            if (cur[r][c] == 1) draw_rect(x + c * 2, y + r * 2, 2, 2, COL_BLACK);
            if (cur[r][c] == 2) draw_rect(x + c * 2, y + r * 2, 2, 2, COL_WHITE);
        }
}
#define TERM_LINES 15
#define LINE_LEN 64
char term_buf[TERM_LINES][LINE_LEN];
int term_count = 0;
char input_buf[56];
int input_len = 0;

void term_print(const char *str) {
    if (term_count < TERM_LINES) k_strcpy(term_buf[term_count++], str);
    else {
        for (int i = 0; i < TERM_LINES - 1; i++) k_strcpy(term_buf[i], term_buf[i + 1]);
        k_strcpy(term_buf[TERM_LINES - 1], str);
    }
}

void render_bios_ui(void) {
    if (temple_mode) { holy.renderTempleUI(fb->width, fb->height, input_buf, input_len); swap_buffers(); return; }
    int W = fb->width, H = fb->height, split_x = (W * 68) / 100;
    draw_rect(0, 0, W, H, COL_BG);
    draw_rect(0, 0, W, 28, COL_BLUE);
    draw_text(W / 2 - 175, 6, "NovaOS BIOS Setup Utility v0.8 (Internet)", COL_WHITE, 2);

    draw_rect(0, 28, W, 30, COL_BLUE);
    const char *tabs[5] = {"Main", "Terminal", "Browser", "Explorer", "Exit"};
    for (int i = 0; i < 5; i++) {
        int tx = 20 + i * 145;
        if (active_tab == i) {
            draw_rect(tx - 8, 30, 136, 28, COL_BG);
            draw_text(tx + 6, 36, tabs[i], COL_BLUE, 2);
        } else draw_text(tx + 6, 36, tabs[i], COL_YELLOW, 2);
    }

    int top_y = 66, bot_y = H - 54;
    draw_box(12, top_y, W - 24, bot_y - top_y, COL_BLUE);
    draw_box(15, top_y + 3, W - 30, bot_y - top_y - 6, COL_BLUE);
    int lx = 28, ly = top_y + 18;

    if (active_tab == 3) {
        int mid_x = W / 2;
        draw_rect(22, ly, W - 44, 30, COL_BLUE);
        draw_text(32, ly + 7, "PATH: ", COL_YELLOW, 2);
        draw_text(128, ly + 7, cur_dir, COL_WHITE, 2);

        draw_rect(W - 430, ly + 3, 95, 24, COL_CYAN); draw_text(W - 420, ly + 9, "[.. Up]", COL_BLACK, 1);
        draw_rect(W - 325, ly + 3, 100, 24, COL_CYAN); draw_text(W - 315, ly + 9, "[+ File]", COL_BLACK, 1);
        draw_rect(W - 215, ly + 3, 95, 24, COL_CYAN); draw_text(W - 205, ly + 9, "[Delete]", COL_BLACK, 1);
        draw_rect(W - 110, ly + 3, 82, 24, COL_CYAN); draw_text(W - 100, ly + 9, "[Edit/Run]", COL_BLACK, 1);

        int panel_y = ly + 38, panel_h = bot_y - panel_y - 14;
        draw_rect(22, panel_y, mid_x - 30, panel_h, 0x000088);
        draw_box(22, panel_y, mid_x - 30, panel_h, COL_WHITE);
        draw_text(34, panel_y + 8, "Name                 Type", COL_YELLOW, 1);
        draw_rect(24, panel_y + 22, mid_x - 34, 2, COL_WHITE);

        int row = 0;
        if (k_strcmp(cur_dir, "/") != 0) {
            int ry = panel_y + 28;
            if (sel_file == -1) draw_rect(26, ry - 2, mid_x - 38, 22, COL_CYAN);
            draw_text(34, ry + 2, "../ (Parent Dir)     <DIR>", sel_file == -1 ? COL_BLACK : COL_WHITE, 1);
            row++;
        }
        for (int i = 0; i < MAX_FILES; i++) {
            if (!files[i].used || k_strcmp(files[i].dir, cur_dir) != 0) continue;
            int ry = panel_y + 28 + row * 24;
            bool sel = (sel_file == i);
            if (sel) draw_rect(26, ry - 2, mid_x - 38, 22, COL_CYAN);
            uint32_t col = sel ? COL_BLACK : (files[i].is_dir ? COL_YELLOW : COL_WHITE);
            draw_text(34, ry + 2, files[i].name, col, 1);
            draw_text(mid_x - 95, ry + 2, files[i].is_dir ? "<DIR>" : "<FILE>", col, 1);
            row++;
        }

        draw_rect(mid_x + 4, panel_y, W - mid_x - 26, panel_h, 0x000088);
        draw_box(mid_x + 4, panel_y, W - mid_x - 26, panel_h, COL_WHITE);
        draw_text(mid_x + 16, panel_y + 8, "File Viewer / Properties", COL_YELLOW, 1);
        draw_rect(mid_x + 6, panel_y + 22, W - mid_x - 30, 2, COL_WHITE);
        if (sel_file >= 0 && sel_file < MAX_FILES && files[sel_file].used) {
            draw_text(mid_x + 16, panel_y + 34, "Name:", COL_CYAN, 1);
            draw_text(mid_x + 70, panel_y + 34, files[sel_file].name, COL_WHITE, 1);
            draw_text(mid_x + 16, panel_y + 54, "Path:", COL_CYAN, 1);
            draw_text(mid_x + 70, panel_y + 54, files[sel_file].dir, COL_WHITE, 1);
            draw_rect(mid_x + 14, panel_y + 74, W - mid_x - 46, 2, COL_CYAN);
            draw_text(mid_x + 16, panel_y + 86, "Content:", COL_YELLOW, 1);
            draw_text(mid_x + 16, panel_y + 110, files[sel_file].content, COL_WHITE, 1);
        }
    } else {
        draw_rect(split_x, top_y + 3, 2, bot_y - top_y - 6, COL_BLUE);
        draw_text(split_x + 25, top_y + 18, "Item Specific Help", COL_BLACK, 2);
        draw_rect(split_x + 15, top_y + 42, W - split_x - 35, 2, COL_BLACK);
        int hx = split_x + 20, hy = top_y + 60;

        if (active_tab == 0) {
            const char *labels[5] = {"Kernel Version:", "Primary HDD:", "File System:", "Network Card:", "Internet DNS:"};
            const char *vals[5] = {
                "[NovaOS v0.8 Bare-Metal]", "[ATA PIO 0x1F0 (novafs.img)]",
                "[NOVAFS Hierarchical]", net_ready ? "[RTL8139 PCI ONLINE]" : "[Offline]",
                "[10.0.2.3 UDP DNS Active]"
            };
            for (int i = 0; i < 5; i++) {
                int ry = ly + 6 + i * 34;
                if (sel_item == i) {
                    draw_rect(lx - 4, ry - 4, split_x - 50, 26, COL_BLUE);
                    draw_text(lx + 4, ry, labels[i], COL_WHITE, 2);
                    draw_text(lx + 250, ry, vals[i], COL_YELLOW, 2);
                } else {
                    draw_text(lx + 4, ry, labels[i], COL_BLUE, 2);
                    draw_text(lx + 250, ry, vals[i], COL_BLACK, 2);
                }
            }
            draw_text(hx, hy, "Press F1 for NovaChrome", COL_BLACK, 1);
            draw_text(hx, hy + 20, "to browse real HTTP", COL_BLUE, 1);
            draw_text(hx, hy + 40, "websites from Internet!", COL_BLUE, 1);
        } else if (active_tab == 1) {
            draw_rect(lx - 4, ly - 4, split_x - 46, bot_y - top_y - 34, COL_BLACK);
            for (int i = 0; i < term_count; i++) draw_text(lx + 6, ly + 6 + i * 18, term_buf[i], COL_WHITE, 2);
            int py = ly + 6 + term_count * 18;
            if (py > bot_y - 36) py = bot_y - 36;
            draw_text(lx + 6, py, "BIOS> ", COL_YELLOW, 2);
            draw_text(lx + 102, py, input_buf, COL_WHITE, 2);
            draw_rect(lx + 102 + input_len * 16, py, 12, 16, COL_YELLOW);
            draw_text(hx, hy, "Shell Commands:", COL_BLACK, 1);
            draw_text(hx, hy + 25, "ls / cd <dir>", COL_BLUE, 1);
            draw_text(hx, hy + 45, "touch <f> <txt>", COL_BLUE, 1);
            draw_text(hx, hy + 65, "cat <f> / rm <f>", COL_BLUE, 1);
        } else if (active_tab == 2) {
        OperaBrowserUI::render(lx, ly, split_x, top_y, bot_y, url_buf, url_len, web_title, html_view, net_status_line);
    } else {
            draw_text(lx + 10, ly + 20, "Exit NovaOS BIOS Setup:", COL_BLUE, 2);
            draw_text(lx + 10, ly + 65, "Press [F10] or [Enter] to Reboot PC", COL_BLACK, 2);
        }
    }

    
        if (edit_mode && sel_file >= 0 && sel_file < MAX_FILES && files[sel_file].used) {
            draw_rect(40, 100, W - 80, H - 180, 0x000000);
            draw_box(40, 100, W - 80, H - 180, COL_YELLOW);
            draw_rect(42, 102, W - 84, 28, COL_BLUE);
            draw_text(54, 108, "NOVA-EDIT (Type text | F2 Save to HDD | ESC Close):", COL_WHITE, 1);
            draw_rect(W - 76, 104, 30, 22, 0xDC1414); draw_text(W - 66, 108, "X", COL_WHITE, 1);
            draw_text(58, 146, files[sel_file].name, COL_YELLOW, 2);
            draw_text(58, 185, files[sel_file].content, COL_WHITE, 2);
        }

    draw_rect(0, H - 48, W, 48, COL_CYAN);
    draw_text(20, H - 32, "F1 Web | F4 Files | F5 Oracle (13 Digits) | F6 Piano | F7 Snake | F10 Reboot", COL_WHITE, 1);
    draw_cursor(mouse_x, mouse_y);
    swap_buffers();
}
int note_counter = 1;

#include "loader.h"
void explorer_open_selected(void) {
    if (sel_file == -1) { k_strcpy(cur_dir, "/"); sel_file = 0; return; }
    if (sel_file >= 0 && sel_file < MAX_FILES && files[sel_file].used) {
        if (files[sel_file].is_dir) {
            char next[16] = "/"; int p = 1;
            for (int i = 0; files[sel_file].name[i] && p < 14; i++) next[p++] = files[sel_file].name[i];
            next[p] = '\0'; k_strcpy(cur_dir, next); sel_file = -1;
            beep(1100, 1200000);
        } else { if (exec_external_app(files[sel_file].name)) { render_bios_ui(); return; } else { edit_mode = true; } }
    }
}

void exec_command(void) {
    char line[LINE_LEN] = "BIOS> "; int pos = 6;
    for (int i = 0; i < input_len && pos < LINE_LEN - 1; i++) line[pos++] = input_buf[i];
    line[pos] = '\0'; term_print(line);
    if (input_len == 0) return;

    if (k_strcmp(input_buf, "help") == 0) term_print("ls, cd <dir>, touch <f> <txt>, cat <f>, rm <f>, fetch");
    else if (k_strcmp(input_buf, "clear") == 0) term_count = 0;
    else if (k_strcmp(input_buf, "ls") == 0) {
        for (int i = 0; i < MAX_FILES; i++)
            if (files[i].used && k_strcmp(files[i].dir, cur_dir) == 0) term_print(files[i].name);
    } else if (input_buf[0]=='c' && input_buf[1]=='d' && input_buf[2]==' ') {
        const char *d = input_buf + 3;
        if (k_strcmp(d, "..") == 0 || k_strcmp(d, "/") == 0) { k_strcpy(cur_dir, "/"); term_print("DIR: /"); }
        else {
            char nd[16] = "/"; int p = 1;
            for (int i = 0; d[i] && p < 14; i++) nd[p++] = d[i];
            nd[p] = '\0'; k_strcpy(cur_dir, nd); term_print(cur_dir);
        }
    } else if (input_buf[0]=='t' && input_buf[1]=='o' && input_buf[2]=='u' && input_buf[3]=='c' && input_buf[4]=='h' && input_buf[5]==' ') {
        char fn[24] = {0}; int p = 6, k = 0;
        while (input_buf[p] && input_buf[p] != ' ' && k < 20) fn[k++] = input_buf[p++];
        const char *txt = (input_buf[p] == ' ') ? (input_buf + p + 1) : "Empty file";
        fs_write(fn, txt); term_print("Saved to HDD!");
    } else if (input_buf[0]=='c' && input_buf[1]=='a' && input_buf[2]=='t' && input_buf[3]==' ') {
        for (int i = 0; i < MAX_FILES; i++)
            if (files[i].used && k_strcmp(files[i].dir, cur_dir) == 0 && k_strcmp(files[i].name, input_buf + 4) == 0) { term_print(files[i].content); return; }
        term_print("Not found.");
    } else if (input_buf[0]=='r' && input_buf[1]=='m' && input_buf[2]==' ') {
        for (int i = 0; i < MAX_FILES; i++)
            if (files[i].used && !files[i].is_dir && k_strcmp(files[i].name, input_buf + 3) == 0) { files[i].used = false; disk_save_fs(); term_print("Deleted."); return; }
    } else if (k_strcmp(input_buf, "ping") == 0) { net_ping_gateway(net_status_line); term_print(net_status_line); }
    else if (input_buf[0]==114 && input_buf[1]==117 && input_buf[2]==110 && input_buf[3]==32) { if (!exec_external_app(input_buf + 4)) term_print("App not found."); } else if (k_strcmp(input_buf, "fetch") == 0) { net_browse_url(url_buf, web_title, html_view); render_bios_ui(); term_print(web_title); }
    else if (k_strcmp(input_buf, "reboot") == 0) outb(0x64, 0xFE);
    else term_print("Unknown command.");
}

static const char sc_ascii[60] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' ',0
};
static const char sc_shift[60] = {
    0,27,'!','@','#','$','%','^','&','*','(',')','_','+','\b','\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,'A','S','D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V','B','N','M','<','>','?',0,'*',0,' ',0
};

void handle_mouse_click(void) {
    int W = fb->width, ly = 84;
    if (edit_mode) { if (mouse_y >= 104 && mouse_y <= 126 && mouse_x >= W - 76 && mouse_x <= W - 46) { edit_mode = false; beep(800, 1000000); } return; }
    if (mouse_y >= 28 && mouse_y <= 58) {
        for (int i = 0; i < 5; i++)
            if (mouse_x >= 12 + i * 145 && mouse_x <= 147 + i * 145) { active_tab = i; beep(1000, 1200000); return; }
    }
    if (active_tab == 2 && mouse_y >= ly + 50 && mouse_y <= ly + 86) {
        if (mouse_x >= 50 && mouse_x <= 165) { net_browse_url(url_buf, web_title, html_view); render_bios_ui(); }
        if (mouse_x >= 166 && mouse_x <= 300) { k_strcpy(url_buf, "info.cern.ch"); url_len = 12; net_browse_url(url_buf, web_title, html_view); render_bios_ui(); }
        if (mouse_x >= 301 && mouse_x <= 470) { k_strcpy(url_buf, "ru.wikipedia.org"); url_len = 16; net_browse_url(url_buf, web_title, html_view); render_bios_ui(); }
    } else if (active_tab == 3) {
        if (mouse_y >= ly + 3 && mouse_y <= ly + 27) {
            if (mouse_x >= W - 430 && mouse_x <= W - 335) { k_strcpy(cur_dir, "/"); sel_file = 0; return; }
            if (mouse_x >= W - 325 && mouse_x <= W - 225) {
                char fn[24] = "FILE_0.TXT"; fn[5] = '0' + (note_counter++ % 10);
                fs_write(fn, "Created inside Linux-style Explorer!"); return;
            }
            if (mouse_x >= W - 215 && mouse_x <= W - 120) {
                if (sel_file >= 0 && !files[sel_file].is_dir) { files[sel_file].used = false; disk_save_fs(); }
                return;
            }
            if (mouse_x >= W - 110 && mouse_x <= W - 28) { explorer_open_selected(); return; }
        }
        int panel_y = ly + 38, row = 0;
        if (k_strcmp(cur_dir, "/") != 0) {
            if (mouse_y >= panel_y + 26 && mouse_y <= panel_y + 48 && mouse_x < W / 2) {
                k_strcpy(cur_dir, "/"); sel_file = 0; return;
            }
            row++;
        }
        for (int i = 0; i < MAX_FILES; i++) {
            if (!files[i].used || k_strcmp(files[i].dir, cur_dir) != 0) continue;
            int ry = panel_y + 28 + row * 24;
            if (mouse_y >= ry - 2 && mouse_y <= ry + 20 && mouse_x < W / 2) {
                if (sel_file == i) explorer_open_selected();
                else sel_file = i;
                return;
            }
            row++;
        }
    } else if (active_tab == 4 && mouse_y >= ly + 60 && mouse_y <= ly + 90) outb(0x64, 0xFE);
}

extern "C" void kmain(void) {
    holy.init();
    if (framebuffer_request.response == NULL || framebuffer_request.response->framebuffer_count < 1)
        for (;;) __asm__("hlt");
    fb = framebuffer_request.response->framebuffers[0];
    mouse_init(); if (kaddr_req.response) phys_offset = kaddr_req.response->physical_base - kaddr_req.response->virtual_base; net_init();
    if (!disk_load_fs()) disk_save_fs();

    term_print("NovaOS v0.8 Ready! Press F1 for Internet Browser.");
    render_bios_ui();

    bool shift = false;
    uint8_t m_cycle = 0, m_pkt[3];
    while (1) {
        uint8_t status = inb(0x64);
        if (status & 1) {
            uint8_t data = inb(0x60);
            if (status & 0x20) {
                m_pkt[m_cycle++] = data;
                if (m_cycle == 3) {
                    m_cycle = 0;
                    if ((m_pkt[0] & 0x80) || (m_pkt[0] & 0x40)) continue;
                    mouse_x += (int)m_pkt[1] - ((m_pkt[0] & 0x10) ? 256 : 0);
                    mouse_y -= (int)m_pkt[2] - ((m_pkt[0] & 0x20) ? 256 : 0);
                    if (mouse_x < 0) mouse_x = 0; if (mouse_y < 0) mouse_y = 0;
                    if (mouse_x >= (int)fb->width - 16) mouse_x = fb->width - 16;
                    if (mouse_y >= (int)fb->height - 24) mouse_y = fb->height - 24;
                    mouse_left = (m_pkt[0] & 1);
                    if (mouse_left && !prev_left) handle_mouse_click();
                    prev_left = mouse_left;
                    render_bios_ui();
                }
            } else {
                if (data == 0x2A || data == 0x36) { shift = true; continue; }
                if (data == 0xAA || data == 0xB6) { shift = false; continue; }
                


                
                if (data == 0x3F || data == 0x40 || data == 0x41) {
                    struct NovaAPI api = { fb->width, fb->height, draw_rect, draw_text, swap_buffers, beep, sys_poll_key, sys_get_mouse, net_browse_url };
                    if (data == 0x3F) oracle_main(&api);
                    if (data == 0x40) piano_main(&api);
                    if (data == 0x41) snake_main(&api);
                    render_bios_ui(); continue;
                }

                if (data == 0x01) { temple_mode = !temple_mode; active_tab = 0; render_bios_ui(); continue; }
            if (temple_mode) {
                if (data >= 60) continue;
                char ch = shift ? sc_shift[data] : sc_ascii[data];
                if (ch == '\n') { holy.exec(input_buf); input_len = 0; input_buf[0] = '\0'; render_bios_ui(); }
                else if (ch == '\b' && input_len > 0) { input_buf[--input_len] = '\0'; render_bios_ui(); }
                else if (ch >= 32 && ch <= 126 && input_len < 48) { input_buf[input_len++] = ch; input_buf[input_len] = '\0'; render_bios_ui(); }
                continue;
            }
                if (data == 0x3B) { active_tab = 2; render_bios_ui(); continue; }
                if (data == 0x3E) { active_tab = 3; render_bios_ui(); continue; }
                if (data == 0x3F) { exec_external_app("ORACLE.EXE"); render_bios_ui(); continue; }
                if (data == 0x44) { outb(0x64, 0xFE); continue; }
                if (data == 0x4B) { active_tab = (active_tab + 4) % 5; render_bios_ui(); continue; }
                if (data == 0x4D) { active_tab = (active_tab + 1) % 5; render_bios_ui(); continue; }
                if (data >= 60) continue;
                char ch = shift ? sc_shift[data] : sc_ascii[data];
                if (active_tab == 1) {
                    if (ch == '\n') { exec_command(); input_len = 0; input_buf[0] = '\0'; render_bios_ui(); }
                    else if (ch == '\b' && input_len > 0) { input_buf[--input_len] = '\0'; render_bios_ui(); }
                    else if (ch >= 32 && ch <= 126 && input_len < 48) { input_buf[input_len++] = ch; input_buf[input_len] = '\0'; render_bios_ui(); }
                } else if (active_tab == 2) {
                    if (ch == '\n') { net_browse_url(url_buf, web_title, html_view); render_bios_ui(); render_bios_ui(); }
                    else if (ch == '\b' && url_len > 0) { url_buf[--url_len] = '\0'; render_bios_ui(); }
                    else if (ch >= 33 && ch <= 126 && url_len < 36) { url_buf[url_len++] = ch; url_buf[url_len] = '\0'; render_bios_ui(); }
                } else if (active_tab == 3 && ch == '\n') { explorer_open_selected(); render_bios_ui(); }
            }
        }
    }
}
