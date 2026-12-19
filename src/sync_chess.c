#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#define SCREEN_MODES 4
#define SCREEN_NET   5

#define MODE_AI      0
#define MODE_HOTSEAT 1
#define MODE_NET     2

int game_mode = MODE_AI;

// Состояние Hot-Seat (скрытое планирование хода двух игроков)
int hs_phase = 0; // 0 = ход Синих, 1 = ход Красных
int hs_bx1 = -1, hs_by1 = -1, hs_bx2 = -1, hs_by2 = -1;

// Состояние сетевой игры (TCP, порт 27015)
SOCKET net_listen_sock = INVALID_SOCKET;
SOCKET net_peer_sock   = INVALID_SOCKET;
int net_is_host = 0;
int net_connected = 0;
char net_ip_input[32] = "127.0.0.1";
char net_local_ip[64] = "127.0.0.1";
char net_status_msg[96] = "ENTER HOST IP AND CLICK CONNECT";

int my_move_ready = 0;
int my_mx1 = -1, my_my1 = -1, my_mx2 = -1, my_my2 = -1;
int opp_move_ready = 0;
int opp_mx1 = -1, opp_my1 = -1, opp_mx2 = -1, opp_my2 = -1;

#include <windows.h>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>
#include <string.h>

#define BOARD_SIZE 8
#define CELL_SIZE 64
#define OFFSET_X 30
#define OFFSET_Y 72
#define MAX_HISTORY 512

// Экраны игры
#define SCREEN_SPLASH  0
#define SCREEN_MENU    1
#define SCREEN_OPTIONS 2
#define SCREEN_GAME    3

int current_screen = SCREEN_SPLASH;
int splash_ticks = 0;

// Настройки (Options)
int opt_sound = 1;        // 1 = ON, 0 = OFF
int opt_show_traces = 1;  // 1 = ON, 0 = OFF
int opt_ai_hard = 1;      // 0 = CASUAL, 1 = TACTICAL
int opt_piece_style = 0;  // 0..4
int opt_color_theme = 0;  // 0..6
int opt_board_theme = 0;  // 0..4

typedef struct {
    const char* name;
    COLORREF p_main, p_hi, p_sh;
    COLORREF e_main, e_hi, e_sh;
} ColorTheme;

const ColorTheme COLOR_THEMES[10] = {
    {"COBALT VS CRIMSON",  RGB(52, 152, 235), RGB(145, 215, 255), RGB(25, 85, 155),  RGB(225, 62, 82),  RGB(255, 155, 165), RGB(140, 28, 45)},
    {"WHITE VS BLACK",     RGB(238, 242, 248),RGB(255, 255, 255), RGB(165, 174, 192),RGB(54, 58, 68),   RGB(112, 118, 134), RGB(26, 28, 34)},
    {"SNOW VS SLATE",      RGB(242, 244, 248),RGB(255, 255, 255), RGB(178, 184, 200),RGB(115, 128, 148),RGB(165, 178, 198), RGB(72, 82, 98)},
    {"OBSIDIAN VS IVORY",  RGB(48, 52, 62),   RGB(108, 114, 130), RGB(24, 26, 32),   RGB(238, 226, 196),RGB(255, 248, 228), RGB(168, 152, 120)},
    {"IVORY VS CRIMSON",   RGB(232, 224, 202),RGB(255, 250, 235), RGB(165, 152, 128),RGB(215, 55, 72),  RGB(255, 145, 158), RGB(130, 25, 38)},
    {"EMERALD VS RUBY",    RGB(46, 195, 118), RGB(145, 245, 185), RGB(22, 115, 65),  RGB(228, 65, 95),  RGB(255, 160, 178), RGB(142, 28, 52)},
    {"GOLD VS VIOLET",     RGB(238, 188, 52), RGB(255, 235, 145), RGB(160, 112, 20), RGB(155, 82, 225), RGB(212, 165, 255), RGB(88, 38, 145)},
    {"CYAN VS MAGENTA",    RGB(42, 210, 225), RGB(155, 248, 255), RGB(18, 122, 138), RGB(228, 68, 175), RGB(255, 165, 228), RGB(140, 30, 102)},
    {"SILVER VS OBSIDIAN", RGB(195, 206, 224),RGB(242, 248, 255), RGB(122, 132, 152),RGB(88, 96, 118),  RGB(142, 152, 178), RGB(48, 54, 70)},
    {"ORANGE VS TEAL",     RGB(242, 132, 42), RGB(255, 198, 135), RGB(165, 75, 18),  RGB(38, 178, 165), RGB(135, 238, 228), RGB(18, 102, 95)}
};

typedef struct {
    const char* name;
    COLORREF light, dark;
} BoardTheme;

const BoardTheme BOARD_THEMES[6] = {
    {"MIDNIGHT SLATE",   RGB(66, 76, 104),  RGB(42, 49, 72)},
    {"SAGE FOREST",      RGB(174, 210, 182),RGB(94, 140, 114)},
    {"CLASSIC WOOD",     RGB(184, 142, 98), RGB(122, 86, 54)},
    {"EMERALD TOURNEY",  RGB(132, 168, 126),RGB(74, 108, 76)},
    {"SANDSTONE DESERT", RGB(198, 172, 132),RGB(142, 116, 82)},
    {"ARCTIC ICE",       RGB(148, 176, 204),RGB(96, 124, 156)}
};

#define MAX_PIECE_SETS 16
char style_names[MAX_PIECE_SETS][32] = {"CLASSIC 8-BIT"};
char extra_sprites[MAX_PIECE_SETS][6][16][17];
int total_piece_sets = 1;

void load_external_piece_sets() {
    total_piece_sets = 1;
    strcpy(style_names[0], "CLASSIC 8-BIT");

    char base_dir[MAX_PATH];
    GetModuleFileNameA(NULL, base_dir, MAX_PATH);
    char* slash = strrchr(base_dir, '\\');
    if (slash) *(slash + 1) = '\0';
    else strcpy(base_dir, ".\\");

    char search_path[MAX_PATH];
    sprintf(search_path, "%ssets\\*.set", base_dir);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (total_piece_sets >= MAX_PIECE_SETS) break;

        char file_path[MAX_PATH];
        sprintf(file_path, "%ssets\\%s", base_dir, fd.cFileName);
        FILE* fp = fopen(file_path, "r");
        if (!fp) continue;

        char line[128];
        int got_name = 0;
        int row_count = 0;
        int slot = total_piece_sets;

        while (fgets(line, sizeof(line), fp)) {
            int l = (int)strlen(line);
            while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) {
                line[--l] = '\0';
            }
            if (l == 0 || line[0] == '#' || (line[0] == '/' && line[1] == '/')) continue;

            if (!got_name) {
                strncpy(style_names[slot], line, 31);
                style_names[slot][31] = '\0';
                got_name = 1;
            } else if (row_count < 96 && l >= 16) {
                int p_idx = row_count / 16;
                int r_idx = row_count % 16;
                memcpy(extra_sprites[slot][p_idx][r_idx], line, 16);
                extra_sprites[slot][p_idx][r_idx][16] = '\0';
                row_count++;
            }
        }
        fclose(fp);

        if (got_name && row_count == 96) {
            total_piece_sets++;
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
}

// Дополнительные наборы загружаются динамически из sets/*.set

// Типы звуков
#define SND_CLICK   1
#define SND_MOVE    2
#define SND_CLASH   3
#define SND_CHECK   4
#define SND_PROMO   5
#define SND_WIN     6
#define SND_LOSE    7
#define SND_SPLASH  8

DWORD WINAPI SoundThread(LPVOID lpParam) {
    int snd = (int)(INT_PTR)lpParam;
    if (snd == SND_CLICK) {
        Beep(750, 35);
    } else if (snd == SND_MOVE) {
        Beep(440, 45);
        Beep(587, 55);
    } else if (snd == SND_CLASH) {
        Beep(220, 60);
        Beep(140, 90);
    } else if (snd == SND_CHECK) {
        Beep(880, 70);
        Beep(660, 70);
        Beep(880, 90);
    } else if (snd == SND_PROMO) {
        Beep(523, 60);
        Beep(659, 60);
        Beep(784, 60);
        Beep(1046, 120);
    } else if (snd == SND_WIN) {
        Beep(523, 80);
        Beep(659, 80);
        Beep(784, 80);
        Beep(1046, 180);
    } else if (snd == SND_LOSE) {
        Beep(392, 110);
        Beep(349, 110);
        Beep(311, 110);
        Beep(261, 220);
    } else if (snd == SND_SPLASH) {
        Beep(330, 70);
        Beep(440, 70);
        Beep(659, 130);
    }
    return 0;
}

#include <math.h>

int opt_music = 1;
HWAVEOUT h_bgm_out = NULL;
WAVEHDR bgm_hdr;
short* bgm_pcm_buf = NULL;
DWORD bgm_pcm_bytes = 0;

void build_bgm_pcm() {
    if (bgm_pcm_buf) return;
    const int sample_rate = 22050;
    const double step_sec = 0.36; // ~83 BPM
    const int total_steps = 64;
    const int total_samples = (int)(sample_rate * step_sec * total_steps);
    bgm_pcm_bytes = (DWORD)(total_samples * sizeof(short));
    bgm_pcm_buf = (short*)malloc(bgm_pcm_bytes);
    if (!bgm_pcm_buf) return;

    const double mel[64] = {
        440.00, 0,      523.25, 659.25,  587.33, 0,      523.25, 440.00,
        392.00, 0,      440.00, 523.25,  493.88, 0,      0,      0,
        349.23, 0,      440.00, 523.25,  587.33, 0,      659.25, 587.33,
        523.25, 0,      493.88, 392.00,  440.00, 0,      0,      0,
        523.25, 0,      659.25, 783.99,  659.25, 0,      587.33, 523.25,
        493.88, 0,      523.25, 587.33,  523.25, 0,      440.00, 0,
        392.00, 0,      440.00, 523.25,  349.23, 0,      392.00, 493.88,
        440.00, 0,      0,      0,       0,      0,      0,      0
    };

    const double bass[16] = {
        110.00, 110.00, 98.00,  98.00,
        87.31,  87.31,  98.00,  98.00,
        130.81, 130.81, 98.00,  98.00,
        87.31,  98.00,  110.00, 110.00
    };

    int step_samples = total_samples / total_steps;
    double ph_m = 0.0, ph_b = 0.0, ph_p = 0.0;

    for (int i = 0; i < total_samples; i++) {
        int step = i / step_samples;
        if (step >= total_steps) step = total_steps - 1;
        int local_i = i % step_samples;
        double local_t = (double)local_i / (double)step_samples;

        double env_m = (local_t < 0.08) ? (local_t / 0.08) : exp(-2.7 * (local_t - 0.08));
        double fm = mel[step];
        double sig_m = 0.0;
        if (fm > 1.0) {
            ph_m += fm / sample_rate;
            if (ph_m >= 1.0) ph_m -= 1.0;
            double tri = 4.0 * fabs(ph_m - 0.5) - 1.0;
            double sinw = sin(2.0 * 3.14159265 * ph_m);
            sig_m = (0.65 * sinw + 0.35 * tri) * env_m * 0.25;
        }

        int bar_step = step / 4;
        int bar_local = i % (step_samples * 4);
        double bar_t = (double)bar_local / (double)(step_samples * 4);
        double env_b = (bar_t < 0.05) ? (bar_t / 0.05) : exp(-1.6 * (bar_t - 0.05));
        double fb = bass[bar_step % 16];
        ph_b += fb / sample_rate;
        if (ph_b >= 1.0) ph_b -= 1.0;
        double sig_b = sin(2.0 * 3.14159265 * ph_b) * env_b * 0.28;

        ph_p += (fb * 3.0) / sample_rate;
        if (ph_p >= 1.0) ph_p -= 1.0;
        double sig_p = sin(2.0 * 3.14159265 * ph_p) * 0.06;

        double mix = (sig_m + sig_b + sig_p) * 16000.0;
        if (mix > 28000.0) mix = 28000.0;
        if (mix < -28000.0) mix = -28000.0;
        bgm_pcm_buf[i] = (short)mix;
    }
}

void update_bg_music() {
    if (opt_music) {
        build_bgm_pcm();
        if (!bgm_pcm_buf) return;
        if (!h_bgm_out) {
            WAVEFORMATEX wfx = {0};
            wfx.wFormatTag = WAVE_FORMAT_PCM;
            wfx.nChannels = 1;
            wfx.nSamplesPerSec = 22050;
            wfx.wBitsPerSample = 16;
            wfx.nBlockAlign = 2;
            wfx.nAvgBytesPerSec = 44100;
            if (waveOutOpen(&h_bgm_out, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
                h_bgm_out = NULL;
                return;
            }
            memset(&bgm_hdr, 0, sizeof(bgm_hdr));
            bgm_hdr.lpData = (LPSTR)bgm_pcm_buf;
            bgm_hdr.dwBufferLength = bgm_pcm_bytes;
            bgm_hdr.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
            bgm_hdr.dwLoops = 0xFFFFFFFF;
            waveOutPrepareHeader(h_bgm_out, &bgm_hdr, sizeof(bgm_hdr));
            waveOutWrite(h_bgm_out, &bgm_hdr, sizeof(bgm_hdr));
        } else {
            waveOutRestart(h_bgm_out);
        }
    } else {
        if (h_bgm_out) {
            waveOutPause(h_bgm_out);
        }
    }
}

void play_sfx(int snd) {
    if (!opt_sound) return;
    HANDLE h = CreateThread(NULL, 0, SoundThread, (LPVOID)(INT_PTR)snd, 0, NULL);
    if (h) CloseHandle(h);
}

// 1: Пешка, 2: Конь, 3: Слон, 4: Ладья, 5: Ферзь, 6: Король
int board[BOARD_SIZE][BOARD_SIZE];
int moved[BOARD_SIZE][BOARD_SIZE];

int ep_blue_x = -1, ep_blue_y = -1;
int ep_red_x  = -1, ep_red_y  = -1;

int last_px1 = -1, last_py1 = -1, last_px2 = -1, last_py2 = -1;
int last_ax1 = -1, last_ay1 = -1, last_ax2 = -1, last_ay2 = -1;

int sel_x = -1, sel_y = -1;
int valid_moves[BOARD_SIZE][BOARD_SIZE];
char status_text[160] = "YOUR TURN: Select a blue piece";
int game_over = 0;

int promo_active = 0;
int promo_x = -1, promo_y = -1;

int dead_blue[32], dead_blue_cnt = 0;
int dead_red[32],  dead_red_cnt  = 0;

int halfmove_clock = 0;

typedef struct {
    int board[BOARD_SIZE][BOARD_SIZE];
    int moved[BOARD_SIZE][BOARD_SIZE];
    int ep_bx, ep_by, ep_rx, ep_ry;
    int lpx1, lpy1, lpx2, lpy2;
    int lax1, lay1, lax2, lay2;
    int dead_blue[32], dead_blue_cnt;
    int dead_red[32], dead_red_cnt;
    int halfmove_clock;
    int notation_cnt;
    int game_over;
    char status[160];
} GameState;

GameState history[MAX_HISTORY];
int hist_len = 0;

// 8-битная палитра
#define COL_BG         RGB(18, 22, 33)
#define COL_PANEL      RGB(26, 31, 46)
#define COL_LIGHT      RGB(66, 76, 104)
#define COL_DARK       RGB(42, 49, 72)
#define COL_SEL        RGB(235, 195, 55)
#define COL_VALID      RGB(75, 190, 115)
#define COL_CHECK      RGB(245, 55, 65)

#define COL_PLAYER     RGB(52, 152, 235)
#define COL_PLAYER_HI  RGB(145, 215, 255)
#define COL_PLAYER_SH  RGB(25, 85, 155)

#define COL_ENEMY      RGB(225, 62, 82)
#define COL_ENEMY_HI   RGB(255, 155, 165)
#define COL_ENEMY_SH   RGB(140, 28, 45)

#define COL_OUTLINE    RGB(14, 16, 22)
#define COL_TEXT       RGB(235, 240, 245)

const char* SPRITES[6][16] = {
    { // 1: Пешка (высота 12px: rows 3..14, единая база row 14)
        "................",
        "................",
        "................",
        "......OOOO......",
        ".....OHHHXO.....",
        "....OHXXXXSO....",
        "....OHXXXXSO....",
        ".....OXXXSO.....",
        ".....OHXXSO.....",
        ".....OHXXSO.....",
        "....OHXXXXSO....",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        "..OSSSSSSSSSSO..",
        "...OOOOOOOOOO...",
        "................"
    },
    { // 2: Конь (высота 14px: rows 1..14, посажен на единую базу row 14)
        "................",
        "......OO.OO.....",
        ".....OHXOHXO....",
        "....OHXXXXXXO...",
        "...OHXOXXXXXXO..",
        "..OHXXXXXXXXXSO.",
        ".OHXXXXXXXXXXSO.",
        ".OHXXXXO.OXXXSO.",
        "..OOOOO..OHXXSO.",
        "........OHXXXSO.",
        ".......OHXXXXSO.",
        "......OHXXXXXSO.",
        ".....OHXXXXXXSO.",
        "....OSSSSSSSSSSO",
        ".....OOOOOOOOOO.",
        "................"
    },
    { // 3: Слон (вытянут до 14px: rows 1..14, единая база row 14)
        "................",
        "......OOOO......",
        ".....OHHHXO.....",
        "......OXXO......",
        ".....OHXXSO.....",
        "....OHXXOXXO....",
        "...OHXXO.OXXO...",
        "...OHXXXXXXSO...",
        "....OHXXXXSO....",
        ".....OHXXSO.....",
        "....OHXXXXSO....",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        "..OSSSSSSSSSSO..",
        "...OOOOOOOOOO...",
        "................"
    },
    { // 4: Ладья (вытянута до 13px: rows 2..14, единая база row 14)
        "................",
        "................",
        "..OOO..OO..OOO..",
        "..OHXOOXXOOXXO..",
        "..OHXXXXXXXXSO..",
        "...OSSSSSSSSO...",
        "....OHXXXXSO....",
        "....OHXXXXSO....",
        "....OHXXXXSO....",
        "....OHXXXXSO....",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        ".OHXXXXXXXXXXSO.",
        ".OSSSSSSSSSSSSO.",
        "..OOOOOOOOOOOO..",
        "................"
    },
    { // 5: Ферзь (вытянут до полных 15px: rows 0..14, единая база row 14)
        ".......OO.......",
        "......OHXO......",
        "..OO.OHXXSO.OO..",
        "..OXOXXXXXXOXO..",
        "...OHXXXXXXSO...",
        "....OSSSSSSO....",
        "....OHXXXXSO....",
        ".....OHXXSO.....",
        ".....OHXXSO.....",
        "....OHXXXXSO....",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        ".OHXXXXXXXXXXSO.",
        ".OSSSSSSSSSSSSO.",
        "..OOOOOOOOOOOO..",
        "................"
    },
    { // 6: Король (вытянут до полных 15px: rows 0..14, единая база row 14)
        "......OOOO......",
        ".....OHHHXO.....",
        "......OXXO......",
        "...OOOOOOOOOO...",
        "..OHXXXXXXXXSO..",
        ".OHXXOOXXOOXXSO.",
        ".OHXXO.OO.OXXSO.",
        ".OHXXXXXXXXXXSO.",
        "..OSSSSSSSSSSO..",
        "...OHXXXXXXSO...",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        ".OHXXXXXXXXXXSO.",
        ".OSSSSSSSSSSSSO.",
        "..OOOOOOOOOOOO..",
        "................"
    }
};


// ==========================================
// 8-БИТНЫЙ ПИКСЕЛЬНЫЙ ШРИФТ (5x7) ДЛЯ ВСЕХ НАДПИСЕЙ В ИГРЕ
// ==========================================
typedef struct {
    char ch;
    const char* rows[7];
} PixelChar;

const PixelChar PIXEL_FONT_5X7[] = {
    {'A', {".XXX.","X...X","X...X","XXXXX","X...X","X...X","X...X"}},
    {'B', {"XXXX.","X...X","X...X","XXXX.","X...X","X...X","XXXX."}},
    {'C', {".XXXX","X....","X....","X....","X....","X....",".XXXX"}},
    {'D', {"XXXX.","X...X","X...X","X...X","X...X","X...X","XXXX."}},
    {'E', {"XXXXX","X....","X....","XXXX.","X....","X....","XXXXX"}},
    {'F', {"XXXXX","X....","X....","XXXX.","X....","X....","X...."}},
    {'G', {".XXXX","X....","X....","X..XX","X...X","X...X",".XXXX"}},
    {'H', {"X...X","X...X","X...X","XXXXX","X...X","X...X","X...X"}},
    {'I', {"XXXXX","..X..","..X..","..X..","..X..","..X..","XXXXX"}},
    {'J', {"..XXX","...X.","...X.","...X.","X..X.","X..X.",".XX.."}},
    {'K', {"X...X","X..X.","X.X..","XX...","X.X..","X..X.","X...X"}},
    {'L', {"X....","X....","X....","X....","X....","X....","XXXXX"}},
    {'M', {"X...X","XX.XX","X.X.X","X...X","X...X","X...X","X...X"}},
    {'N', {"X...X","XX..X","X.X.X","X..XX","X...X","X...X","X...X"}},
    {'O', {".XXX.","X...X","X...X","X...X","X...X","X...X",".XXX."}},
    {'P', {"XXXX.","X...X","X...X","XXXX.","X....","X....","X...."}},
    {'Q', {".XXX.","X...X","X...X","X...X","X.X.X","X..X.",".XX.X"}},
    {'R', {"XXXX.","X...X","X...X","XXXX.","X.X..","X..X.","X...X"}},
    {'S', {".XXXX","X....","X....",".XXX.","....X","....X","XXXX."}},
    {'T', {"XXXXX","..X..","..X..","..X..","..X..","..X..","..X.."}},
    {'U', {"X...X","X...X","X...X","X...X","X...X","X...X",".XXX."}},
    {'V', {"X...X","X...X","X...X","X...X","X...X",".X.X.","..X.."}},
    {'W', {"X...X","X...X","X...X","X...X","X.X.X","XX.XX","X...X"}},
    {'X', {"X...X","X...X",".X.X.","..X..",".X.X.","X...X","X...X"}},
    {'Y', {"X...X","X...X",".X.X.","..X..","..X..","..X..","..X.."}},
    {'Z', {"XXXXX","....X","...X.","..X..",".X...","X....","XXXXX"}},
    {'0', {".XXX.","X..XX","X.X.X","XX..X","X...X","X...X",".XXX."}},
    {'1', {"..X..",".XX..","..X..","..X..","..X..","..X..",".XXX."}},
    {'2', {".XXX.","X...X","....X","..XX.",".X...","X....","XXXXX"}},
    {'3', {"XXXX.","....X","....X",".XXX.","....X","....X","XXXX."}},
    {'4', {"X..X.","X..X.","X..X.","XXXXX","...X.","...X.","...X."}},
    {'5', {"XXXXX","X....","XXXX.","....X","....X","X...X",".XXX."}},
    {'6', {".XXX.","X....","XXXX.","X...X","X...X","X...X",".XXX."}},
    {'7', {"XXXXX","....X","...X.","..X..",".X...",".X...",".X..."}},
    {'8', {".XXX.","X...X","X...X",".XXX.","X...X","X...X",".XXX."}},
    {'9', {".XXX.","X...X","X...X",".XXXX","....X","....X",".XXX."}},
    {':', {".....","..X..","..X..",".....","..X..","..X..","....."}},
    {'.', {".....",".....",".....",".....",".....","..X..","..X.."}},
    {',', {".....",".....",".....",".....",".....","..X..",".X..."}},
    {'-', {".....",".....",".....",".XXX.",".....",".....","....."}},
    {'+', {".....","..X..","..X..","XXXXX","..X..","..X..","....."}},
    {'*', {".....","X.X.X",".XXX.","XXXXX",".XXX.","X.X.X","....."}},
    {'/', {"....X","...X.","...X.","..X..",".X...",".X...","X...."}},
    {'!', {"..X..","..X..","..X..","..X..","..X..",".....","..X.."}},
    {'(', {"...X.","..X..",".X...",".X...",".X...","..X..","...X."}},
    {')', {".X...","..X..","...X.","...X.","...X.","..X..",".X..."}},
    {'[', {".XXX.",".X...",".X...",".X...",".X...",".X...",".XXX."}},
    {']', {".XXX.","...X.","...X.","...X.","...X.","...X.",".XXX."}},
    {'<', {"...X.","..X..",".X...","X....",".X...","..X..","...X."}},
    {'>', {".X...","..X..","...X.","....X","...X.","..X..",".X..."}},
    {'#', {".X.X.","XXXXX",".X.X.",".X.X.","XXXXX",".X.X.","....."}},
    {'|', {"..X..","..X..","..X..","..X..","..X..","..X..","..X.."}},
    {' ', {".....",".....",".....",".....",".....",".....","....."}}
};

const char* const* find_pixel_glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    int count = (int)(sizeof(PIXEL_FONT_5X7) / sizeof(PIXEL_FONT_5X7[0]));
    for (int i = 0; i < count; i++) {
        if (PIXEL_FONT_5X7[i].ch == c) return PIXEL_FONT_5X7[i].rows;
    }
    return PIXEL_FONT_5X7[count - 1].rows;
}

int pixel_text_width(const char* text, int scale) {
    int len = (int)strlen(text);
    if (len <= 0) return 0;
    return len * (6 * scale) - scale;
}

void draw_pixel_text(HDC hdc, int x, int y, int scale, COLORREF col, int shadow, const char* text) {
    HBRUSH hMain = CreateSolidBrush(col);
    HBRUSH hShad = shadow ? CreateSolidBrush(COL_OUTLINE) : NULL;

    int cx = x;
    for (int i = 0; text[i] != '\0'; i++) {
        const char* const* glyph = find_pixel_glyph(text[i]);
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 5; c++) {
                if (glyph[r][c] == 'X') {
                    if (shadow) {
                        RECT rS = {
                            cx + c * scale + scale,
                            y + r * scale + scale,
                            cx + (c + 1) * scale + scale,
                            y + (r + 1) * scale + scale
                        };
                        FillRect(hdc, &rS, hShad);
                    }
                    RECT rP = {
                        cx + c * scale,
                        y + r * scale,
                        cx + (c + 1) * scale,
                        y + (r + 1) * scale
                    };
                    FillRect(hdc, &rP, hMain);
                }
            }
        }
        cx += 6 * scale;
    }

    DeleteObject(hMain);
    if (hShad) DeleteObject(hShad);
}

void draw_pixel_text_centered(HDC hdc, RECT rc, int scale, COLORREF col, int shadow, const char* text) {
    int tw = pixel_text_width(text, scale);
    int th = 7 * scale;
    int tx = rc.left + ((rc.right - rc.left) - tw) / 2;
    int ty = rc.top + ((rc.bottom - rc.top) - th) / 2;
    draw_pixel_text(hdc, tx, ty, scale, col, shadow, text);
}

// ==========================================
// СТРОКА НОТАЦИИ ПАРТИИ
// ==========================================
#define MAX_NOTATION_MOVES 256
char notation_log[MAX_NOTATION_MOVES][28];
int notation_cnt = 0;
int notation_scroll = 0;
int hide_gameover_modal = 0;
char result_title[48] = "";
char result_detail[128] = "";

char piece_letter(int piece) {
    int t = abs(piece);
    if (t == 2) return 'N';
    if (t == 3) return 'B';
    if (t == 4) return 'R';
    if (t == 5) return 'Q';
    if (t == 6) return 'K';
    return 0;
}

void format_single_move_not(char* out, int piece, int x1, int y1, int x2, int y2, int cap, int clash, int castle, char check_suf) {
    if (x1 < 0 || x2 < 0 || (x1 == x2 && y1 == y2)) {
        strcpy(out, "--");
        return;
    }
    if (castle) {
        strcpy(out, (x2 == 6) ? "O-O" : "O-O-O");
    } else {
        char pl = piece_letter(piece);
        char f1 = (char)('a' + x1);
        char r1 = (char)('8' - y1);
        char f2 = (char)('a' + x2);
        char r2 = (char)('8' - y2);
        const char* mid = clash ? "*" : (cap ? "x" : "-");
        if (pl) sprintf(out, "%c%c%c%s%c%c", pl, f1, r1, mid, f2, r2);
        else    sprintf(out, "%c%c%s%c%c", f1, r1, mid, f2, r2);
    }
    if (check_suf != 0) {
        int l = (int)strlen(out);
        out[l] = check_suf;
        out[l + 1] = '\0';
    }
}

void record_turn_notation(int p_piece, int px1, int py1, int px2, int py2, int p_cap, int p_castle, char p_suf,
                          int a_piece, int ax1, int ay1, int ax2, int ay2, int a_cap, int a_castle, char a_suf,
                          int clash_found) {
    if (notation_cnt >= MAX_NOTATION_MOVES) {
        memmove(&notation_log[0], &notation_log[1], sizeof(notation_log[0]) * (MAX_NOTATION_MOVES - 1));
        notation_cnt = MAX_NOTATION_MOVES - 1;
    }
    char m_blue[18], m_red[18];
    format_single_move_not(m_blue, p_piece, px1, py1, px2, py2, p_cap, clash_found, p_castle, p_suf);
    if (ax1 != -1) {
        format_single_move_not(m_red, a_piece, ax1, ay1, ax2, ay2, a_cap, clash_found, a_castle, a_suf);
    } else {
        strcpy(m_red, "--");
    }
    sprintf(notation_log[notation_cnt], "%d.%s/%s", hist_len, m_blue, m_red);
    notation_cnt++;
    if (notation_cnt > 10) notation_scroll = notation_cnt - 10;
}

void copy_notation_to_clipboard(HWND hwnd) {
    char full_buf[8192] = "";
    strcat(full_buf, "SYNCHESS MATCH NOTATION:\r\n");
    for (int i = 0; i < notation_cnt; i++) {
        strcat(full_buf, notation_log[i]);
        if ((i + 1) % 4 == 0) strcat(full_buf, "\r\n");
        else strcat(full_buf, "  ");
    }
    if (result_title[0] != '\0') {
        strcat(full_buf, "\r\nRESULT: ");
        strcat(full_buf, result_title);
        if (result_detail[0] != '\0') {
            strcat(full_buf, " (");
            strcat(full_buf, result_detail);
            strcat(full_buf, ")");
        }
    }

    size_t len = strlen(full_buf) + 1;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
    if (!hMem) return;
    memcpy(GlobalLock(hMem), full_buf, len);
    GlobalUnlock(hMem);

    if (OpenClipboard(hwnd)) {
        EmptyClipboard();
        SetClipboardData(CF_TEXT, hMem);
        CloseClipboard();
        play_sfx(SND_PROMO);
        sprintf(status_text, "COPIED %d TURNS TO CLIPBOARD!", notation_cnt);
    } else {
        GlobalFree(hMem);
    }
}


int in_bounds(int x, int y) {
    return x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE;
}

void add_dead(int piece) {
    if (piece > 0 && dead_blue_cnt < 32) dead_blue[dead_blue_cnt++] = piece;
    if (piece < 0 && dead_red_cnt  < 32) dead_red[dead_red_cnt++]   = abs(piece);
}

void push_history() {
    if (hist_len >= MAX_HISTORY) {
        memmove(&history[0], &history[1], sizeof(GameState) * (MAX_HISTORY - 1));
        hist_len = MAX_HISTORY - 1;
    }
    GameState *st = &history[hist_len++];
    memcpy(st->board, board, sizeof(board));
    memcpy(st->moved, moved, sizeof(moved));
    st->ep_bx = ep_blue_x; st->ep_by = ep_blue_y;
    st->ep_rx = ep_red_x;  st->ep_ry = ep_red_y;
    st->lpx1 = last_px1; st->lpy1 = last_py1; st->lpx2 = last_px2; st->lpy2 = last_py2;
    st->lax1 = last_ax1; st->lay1 = last_ay1; st->lax2 = last_ax2; st->lay2 = last_ay2;
    memcpy(st->dead_blue, dead_blue, sizeof(dead_blue));
    st->dead_blue_cnt = dead_blue_cnt;
    memcpy(st->dead_red, dead_red, sizeof(dead_red));
    st->dead_red_cnt = dead_red_cnt;
    st->halfmove_clock = halfmove_clock;
    st->notation_cnt = notation_cnt;
    st->game_over = game_over;
    strcpy(st->status, status_text);
}

void jump_to_history(int target_idx) {
    if (target_idx < 0 || target_idx >= hist_len || promo_active) return;
    play_sfx(SND_CLICK);
    GameState *st = &history[target_idx];
    memcpy(board, st->board, sizeof(board));
    memcpy(moved, st->moved, sizeof(moved));
    ep_blue_x = st->ep_bx; ep_blue_y = st->ep_by;
    ep_red_x  = st->ep_rx; ep_red_y  = st->ep_ry;
    last_px1 = st->lpx1; last_py1 = st->lpy1; last_px2 = st->lpx2; last_py2 = st->lpy2;
    last_ax1 = st->lax1; last_ay1 = st->lay1; last_ax2 = st->lax2; last_ay2 = st->lay2;
    memcpy(dead_blue, st->dead_blue, sizeof(dead_blue));
    dead_blue_cnt = st->dead_blue_cnt;
    memcpy(dead_red, st->dead_red, sizeof(dead_red));
    dead_red_cnt = st->dead_red_cnt;
    halfmove_clock = st->halfmove_clock;
    notation_cnt = st->notation_cnt;
    hist_len = target_idx;
    game_over = 0;
    hide_gameover_modal = 0;
    hs_phase = 0; hs_bx1 = hs_by1 = hs_bx2 = hs_by2 = -1;
    my_move_ready = 0; opp_move_ready = 0;
    result_title[0] = '\0';
    result_detail[0] = '\0';
    sel_x = -1; sel_y = -1;
    sprintf(status_text, "JUMPED TO TURN %d (CONTINUE PLAYING)", target_idx + 1);
}

void pop_history() {
    if (hist_len <= 0 || promo_active) return;
    play_sfx(SND_CLICK);
    GameState *st = &history[--hist_len];
    memcpy(board, st->board, sizeof(board));
    memcpy(moved, st->moved, sizeof(moved));
    ep_blue_x = st->ep_bx; ep_blue_y = st->ep_by;
    ep_red_x  = st->ep_rx; ep_red_y  = st->ep_ry;
    last_px1 = st->lpx1; last_py1 = st->lpy1; last_px2 = st->lpx2; last_py2 = st->lpy2;
    last_ax1 = st->lax1; last_ay1 = st->lay1; last_ax2 = st->lax2; last_ay2 = st->lay2;
    memcpy(dead_blue, st->dead_blue, sizeof(dead_blue));
    dead_blue_cnt = st->dead_blue_cnt;
    memcpy(dead_red, st->dead_red, sizeof(dead_red));
    dead_red_cnt = st->dead_red_cnt;
    halfmove_clock = st->halfmove_clock;
    notation_cnt = st->notation_cnt;
    game_over = st->game_over;
    sel_x = -1; sel_y = -1;
    sprintf(status_text, "UNDO: Reverted 1 turn (History: %d)", hist_len);
}

// Проверка, находится ли клетка (tx, ty) под боем/защитой фигур стороны attacker_side
// Исключая возможную фигуру на (ignore_x, ignore_y)
int is_square_attacked_ex(int b[BOARD_SIZE][BOARD_SIZE], int tx, int ty, int attacker_side, int ignore_x, int ignore_y) {
    // Пешки
    int pawn_src_y = ty + attacker_side;
    if (in_bounds(tx - 1, pawn_src_y) && !(tx - 1 == ignore_x && pawn_src_y == ignore_y) &&
        b[pawn_src_y][tx - 1] == 1 * attacker_side) return 1;
    if (in_bounds(tx + 1, pawn_src_y) && !(tx + 1 == ignore_x && pawn_src_y == ignore_y) &&
        b[pawn_src_y][tx + 1] == 1 * attacker_side) return 1;

    // Кони
    int jumps[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
    for (int i = 0; i < 8; i++) {
        int nx = tx + jumps[i][0], ny = ty + jumps[i][1];
        if (in_bounds(nx, ny) && !(nx == ignore_x && ny == ignore_y) &&
            b[ny][nx] == 2 * attacker_side) return 1;
    }

    // Король
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            int nx = tx + dx, ny = ty + dy;
            if (in_bounds(nx, ny) && !(nx == ignore_x && ny == ignore_y) &&
                b[ny][nx] == 6 * attacker_side) return 1;
        }
    }

    // Диагонали (Слон = 3, Ферзь = 5)
    int diag[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
    for (int d = 0; d < 4; d++) {
        for (int step = 1; step < BOARD_SIZE; step++) {
            int nx = tx + diag[d][0] * step, ny = ty + diag[d][1] * step;
            if (!in_bounds(nx, ny)) break;
            if (nx == ignore_x && ny == ignore_y) continue;
            int p = b[ny][nx];
            if (p != 0) {
                if (p == 3 * attacker_side || p == 5 * attacker_side) return 1;
                break;
            }
        }
    }

    // Прямые (Ладья = 4, Ферзь = 5)
    int ortho[4][2] = {{0,-1},{0,1},{-1,0},{1,0}};
    for (int d = 0; d < 4; d++) {
        for (int step = 1; step < BOARD_SIZE; step++) {
            int nx = tx + ortho[d][0] * step, ny = ty + ortho[d][1] * step;
            if (!in_bounds(nx, ny)) break;
            if (nx == ignore_x && ny == ignore_y) continue;
            int p = b[ny][nx];
            if (p != 0) {
                if (p == 4 * attacker_side || p == 5 * attacker_side) return 1;
                break;
            }
        }
    }
    return 0;
}

int is_square_attacked(int b[BOARD_SIZE][BOARD_SIZE], int tx, int ty, int attacker_side) {
    return is_square_attacked_ex(b, tx, ty, attacker_side, -1, -1);
}

int is_king_in_check(int b[BOARD_SIZE][BOARD_SIZE], int side) {
    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            if (b[y][x] == 6 * side) {
                return is_square_attacked(b, x, y, -side);
            }
        }
    }
    return 1;
}

void calc_pseudo_moves(int sx, int sy, int moves[BOARD_SIZE][BOARD_SIZE]) {
    for (int y = 0; y < BOARD_SIZE; y++)
        for (int x = 0; x < BOARD_SIZE; x++)
            moves[y][x] = 0;

    int piece = board[sy][sx];
    if (piece == 0) return;
    int side = (piece > 0) ? 1 : -1;
    int type = abs(piece);

    if (type == 1) {
        int dy = -side;
        int ny = sy + dy;
        if (in_bounds(sx, ny) && board[ny][sx] == 0) {
            moves[ny][sx] = 1;
            int start_row = (side == 1) ? 6 : 1;
            int ny2 = sy + dy * 2;
            if (sy == start_row && in_bounds(sx, ny2) && board[ny2][sx] == 0) {
                moves[ny2][sx] = 1;
            }
        }
        for (int dx = -1; dx <= 1; dx += 2) {
            int nx = sx + dx;
            if (in_bounds(nx, ny)) {
                if (board[ny][nx] * side < 0) moves[ny][nx] = 1;
                if (side == 1 && nx == ep_red_x && ny == ep_red_y) moves[ny][nx] = 1;
                if (side == -1 && nx == ep_blue_x && ny == ep_blue_y) moves[ny][nx] = 1;
            }
        }
    } else if (type == 2) {
        int jumps[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
        for (int i = 0; i < 8; i++) {
            int nx = sx + jumps[i][0], ny = sy + jumps[i][1];
            if (in_bounds(nx, ny) && board[ny][nx] * side <= 0)
                moves[ny][nx] = 1;
        }
    } else if (type == 3) {
        int dirs[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
        for (int d = 0; d < 4; d++) {
            for (int step = 1; step < BOARD_SIZE; step++) {
                int nx = sx + dirs[d][0] * step, ny = sy + dirs[d][1] * step;
                if (!in_bounds(nx, ny)) break;
                if (board[ny][nx] * side > 0) break;
                moves[ny][nx] = 1;
                if (board[ny][nx] * side < 0) break;
            }
        }
    } else if (type == 4) {
        int dirs[4][2] = {{0,-1},{0,1},{-1,0},{1,0}};
        for (int d = 0; d < 4; d++) {
            for (int step = 1; step < BOARD_SIZE; step++) {
                int nx = sx + dirs[d][0] * step, ny = sy + dirs[d][1] * step;
                if (!in_bounds(nx, ny)) break;
                if (board[ny][nx] * side > 0) break;
                moves[ny][nx] = 1;
                if (board[ny][nx] * side < 0) break;
            }
        }
    } else if (type == 5) {
        int dirs[8][2] = {{-1,-1},{1,-1},{-1,1},{1,1},{0,-1},{0,1},{-1,0},{1,0}};
        for (int d = 0; d < 8; d++) {
            for (int step = 1; step < BOARD_SIZE; step++) {
                int nx = sx + dirs[d][0] * step, ny = sy + dirs[d][1] * step;
                if (!in_bounds(nx, ny)) break;
                if (board[ny][nx] * side > 0) break;
                moves[ny][nx] = 1;
                if (board[ny][nx] * side < 0) break;
            }
        }
    } else if (type == 6) {
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0) continue;
                int nx = sx + dx, ny = sy + dy;
                if (in_bounds(nx, ny) && board[ny][nx] * side <= 0)
                    moves[ny][nx] = 1;
            }
        }
        int home_y = (side == 1) ? 7 : 0;
        if (sx == 4 && sy == home_y && !moved[home_y][4] && !is_king_in_check(board, side)) {
            if (board[home_y][7] == 4 * side && !moved[home_y][7] &&
                board[home_y][5] == 0 && board[home_y][6] == 0 &&
                !is_square_attacked(board, 5, home_y, -side) &&
                !is_square_attacked(board, 6, home_y, -side)) {
                moves[home_y][6] = 1;
            }
            if (board[home_y][0] == 4 * side && !moved[home_y][0] &&
                board[home_y][1] == 0 && board[home_y][2] == 0 && board[home_y][3] == 0 &&
                !is_square_attacked(board, 3, home_y, -side) &&
                !is_square_attacked(board, 2, home_y, -side)) {
                moves[home_y][2] = 1;
            }
        }
    }
}

void calc_moves(int sx, int sy, int moves[BOARD_SIZE][BOARD_SIZE]) {
    calc_pseudo_moves(sx, sy, moves);
    int piece = board[sy][sx];
    if (piece == 0) return;
    int side = (piece > 0) ? 1 : -1;
    int type = abs(piece);

    for (int ty = 0; ty < BOARD_SIZE; ty++) {
        for (int tx = 0; tx < BOARD_SIZE; tx++) {
            if (!moves[ty][tx]) continue;

            int tmp[BOARD_SIZE][BOARD_SIZE];
            memcpy(tmp, board, sizeof(tmp));
            tmp[ty][tx] = piece;
            tmp[sy][sx] = 0;

            if (type == 1 && tx != sx && board[ty][tx] == 0) {
                tmp[sy][tx] = 0;
            }
            if (type == 6 && abs(tx - sx) == 2) {
                if (tx == 6) { tmp[sy][5] = 4 * side; tmp[sy][7] = 0; }
                if (tx == 2) { tmp[sy][3] = 4 * side; tmp[sy][0] = 0; }
            }

            if (is_king_in_check(tmp, side)) {
                moves[ty][tx] = 0;
            }
        }
    }

    // В режиме двойного шаха псевдо-легальные ходы разрешаются ТОЛЬКО если у всей стороны
    // вообще не осталось ни одного легального хода, спасающего своего Короля
    if (is_king_in_check(board, 1) && is_king_in_check(board, -1)) {
        int side_has_escape = 0;
        for (int y = 0; y < BOARD_SIZE && !side_has_escape; y++) {
            for (int x = 0; x < BOARD_SIZE && !side_has_escape; x++) {
                if (board[y][x] * side > 0) {
                    int test_m[BOARD_SIZE][BOARD_SIZE];
                    calc_pseudo_moves(x, y, test_m);
                    for (int ty = 0; ty < BOARD_SIZE && !side_has_escape; ty++) {
                        for (int tx = 0; tx < BOARD_SIZE && !side_has_escape; tx++) {
                            if (!test_m[ty][tx]) continue;
                            int tmp2[BOARD_SIZE][BOARD_SIZE];
                            memcpy(tmp2, board, sizeof(tmp2));
                            tmp2[ty][tx] = board[y][x];
                            tmp2[y][x] = 0;
                            if (!is_king_in_check(tmp2, side)) side_has_escape = 1;
                        }
                    }
                }
            }
        }
        if (!side_has_escape) {
            calc_pseudo_moves(sx, sy, moves);
        }
    }
}

int build_slide_path(int piece, int x1, int y1, int x2, int y2, int path[16][2]);

int has_any_legal_move(int side) {
    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            if (board[y][x] * side > 0) {
                int m[BOARD_SIZE][BOARD_SIZE];
                calc_pseudo_moves(x, y, m);
                for (int ty = 0; ty < BOARD_SIZE; ty++) {
                    for (int tx = 0; tx < BOARD_SIZE; tx++) {
                        if (!m[ty][tx]) continue;
                        int tmp[BOARD_SIZE][BOARD_SIZE];
                        memcpy(tmp, board, sizeof(tmp));
                        tmp[ty][tx] = board[y][x];
                        tmp[y][x] = 0;
                        if (!is_king_in_check(tmp, side)) return 1;
                    }
                }
            }
        }
    }
    return 0;
}

int ai_piece_val(int p) {
    switch (abs(p)) {
        case 1: return 100;
        case 2: return 320;
        case 3: return 335;
        case 4: return 500;
        case 5: return 920;
        case 6: return 20000;
        default: return 0;
    }
}

int ai_pst_bonus(int p, int x, int y, int endgame) {
    int t = abs(p);
    int r = (p < 0) ? y : (7 - y); // 0 = своя базовая линия, 7 = линия превращения
    int center_dist = abs(3 - x) + abs(3 - y);
    if (t == 1) {
        int adv[8] = {0, 4, 10, 22, 38, 65, 115, 0};
        return adv[r] + (3 - abs(3 - x)) * 3;
    }
    if (t == 2) return (4 - center_dist) * 9 - (r == 0 ? 12 : 0);
    if (t == 3) return (4 - center_dist) * 6 - (r == 0 ? 10 : 0);
    if (t == 4) return (r == 6 ? 22 : 0) + (3 - abs(3 - x)) * 3;
    if (t == 5) return (4 - center_dist) * 4;
    if (t == 6) {
        if (endgame) return (4 - center_dist) * 12;
        return (r == 0 && (x <= 2 || x >= 6)) ? 24 : -(r * 14);
    }
    return 0;
}

int evaluate_sim_board(int b[BOARD_SIZE][BOARD_SIZE]) {
    int score = 0;
    int total_mat = 0;
    int rkx = -1, rky = -1, bkx = -1, bky = -1;

    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            int p = b[y][x];
            if (!p) continue;
            int v = ai_piece_val(p);
            if (abs(p) < 6) total_mat += v;
            if (p == -6) { rkx = x; rky = y; }
            if (p ==  6) { bkx = x; bky = y; }
        }
    }

    if (rkx == -1) return -18000;
    if (bkx == -1) return  18000;

    int endgame = (total_mat <= 2600);

    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            int p = b[y][x];
            if (!p) continue;
            int val = ai_piece_val(p) + ai_pst_bonus(p, x, y, endgame);
            if (p < 0) {
                score += val;
                if (abs(p) < 6) {
                    int att = is_square_attacked(b, x, y, 1);
                    int def = is_square_attacked(b, x, y, -1);
                    if (att && !def) score -= (ai_piece_val(p) * 3) / 4;
                    else if (att && def) score -= ai_piece_val(p) / 6;
                }
            } else {
                score -= val;
                if (abs(p) < 6) {
                    int att = is_square_attacked(b, x, y, -1);
                    int def = is_square_attacked(b, x, y, 1);
                    if (att && !def) score += (ai_piece_val(p) * 2) / 3;
                }
            }
        }
    }

    // Эндшпильное дожатие (Mop-Up): при перевесе оттесняем синего Короля к краю и сближаем своего Короля
    if (endgame && score > 250) {
        int b_edge = abs(3 - bkx) + abs(3 - bky);
        int k_dist = abs(rkx - bkx) + abs(rky - bky);
        score += b_edge * 18 + (14 - k_dist) * 8;
    }

    if (is_king_in_check(b, 1))  score += 65;
    if (is_king_in_check(b, -1)) score -= 85;
    return score;
}

void simulate_sync_pair(int src[BOARD_SIZE][BOARD_SIZE],
                        int bx1, int by1, int bx2, int by2,
                        int rx1, int ry1, int rx2, int ry2,
                        int out[BOARD_SIZE][BOARD_SIZE]) {
    memcpy(out, src, sizeof(int) * BOARD_SIZE * BOARD_SIZE);
    int bp = (bx1 >= 0) ? out[by1][bx1] : 0;
    int rp = (rx1 >= 0) ? out[ry1][rx1] : 0;

    if (bx1 >= 0) out[by1][bx1] = 0;
    if (rx1 >= 0) out[ry1][rx1] = 0;

    if (bx1 < 0) {
        if (rx1 >= 0) out[ry2][rx2] = rp;
        return;
    }
    if (rx1 < 0) {
        out[by2][bx2] = bp;
        return;
    }

    int bw = abs(bp), rw = abs(rp);
    // Встречный обмен клетками
    if (bx2 == rx1 && by2 == ry1 && rx2 == bx1 && ry2 == by1) {
        if (bw == 6 && rw == 6) { out[by1][bx1] = bp; out[ry1][rx1] = rp; }
        else if (bw == 6) { out[by2][bx2] = bp; }
        else if (rw == 6) { out[ry2][rx2] = rp; }
        return;
    }
    // Столкновение на одной целевой клетке
    if (bx2 == rx2 && by2 == ry2) {
        if (bw > rw) out[by2][bx2] = bp;
        else if (rw > bw) out[ry2][rx2] = rp;
        return;
    }
    // Пересечение скользящих траекторий
    int p1[16][2], p2[16][2];
    int l1 = build_slide_path(bp, bx1, by1, bx2, by2, p1);
    int l2 = build_slide_path(rp, rx1, ry1, rx2, ry2, p2);
    for (int i = 1; i < l1; i++) {
        for (int j = 1; j < l2; j++) {
            if ((p1[i][0] == p2[j][0] && p1[i][1] == p2[j][1]) ||
                (p1[i][0] == p2[j - 1][0] && p1[i][1] == p2[j - 1][1] &&
                 p1[i - 1][0] == p2[j][0] && p1[i - 1][1] == p2[j][1])) {
                int cx = p1[i][0], cy = p1[i][1];
                if (bw > rw) out[cy][cx] = bp;
                else if (rw > bw) out[cy][cx] = rp;
                return;
            }
        }
    }

    if (abs(out[by2][bx2]) != 6) out[by2][bx2] = bp;
    if (abs(out[ry2][rx2]) != 6) out[ry2][rx2] = rp;
}

typedef struct {
    int x1, y1, x2, y2;
    int quick_score;
} AiCandMove;

void pick_ai_move(int *ax1, int *ay1, int *ax2, int *ay2) {
    *ax1 = -1; *ay1 = -1; *ax2 = -1; *ay2 = -1;

    AiCandMove red_cands[160];
    int red_cnt = 0;

    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            if (board[y][x] < 0) {
                int m[BOARD_SIZE][BOARD_SIZE];
                calc_moves(x, y, m);
                for (int ty = 0; ty < BOARD_SIZE; ty++) {
                    for (int tx = 0; tx < BOARD_SIZE; tx++) {
                        if (!m[ty][tx] || red_cnt >= 160) continue;
                        int qs = 0;
                        if (board[ty][tx] > 0) qs += ai_piece_val(board[ty][tx]) * 2;
                        if (is_square_attacked(board, x, y, 1)) qs += ai_piece_val(board[y][x]) / 2;
                        if (is_square_attacked(board, tx, ty, 1)) qs -= ai_piece_val(board[y][x]);
                        red_cands[red_cnt++] = (AiCandMove){x, y, tx, ty, qs};
                    }
                }
            }
        }
    }

    if (red_cnt == 0) return;

    // Сортируем ходы-кандидаты красных по предварительной тактической важности
    for (int i = 0; i < red_cnt - 1; i++) {
        for (int j = i + 1; j < red_cnt; j++) {
            if (red_cands[j].quick_score > red_cands[i].quick_score) {
                AiCandMove tmp = red_cands[i];
                red_cands[i] = red_cands[j];
                red_cands[j] = tmp;
            }
        }
    }

    // Собираем топ-12 самых опасных ответных ходов синих для матрицы одновременных исходов
    AiCandMove blue_cands[160];
    int blue_cnt = 0;
    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            if (board[y][x] > 0) {
                int m[BOARD_SIZE][BOARD_SIZE];
                calc_moves(x, y, m);
                for (int ty = 0; ty < BOARD_SIZE; ty++) {
                    for (int tx = 0; tx < BOARD_SIZE; tx++) {
                        if (!m[ty][tx] || blue_cnt >= 160) continue;
                        int qs = 0;
                        if (board[ty][tx] < 0) qs += ai_piece_val(board[ty][tx]) * 3;
                        if (abs(3 - tx) + abs(3 - ty) <= 2) qs += 25;
                        blue_cands[blue_cnt++] = (AiCandMove){x, y, tx, ty, qs};
                    }
                }
            }
        }
    }

    for (int i = 0; i < blue_cnt - 1; i++) {
        for (int j = i + 1; j < blue_cnt; j++) {
            if (blue_cands[j].quick_score > blue_cands[i].quick_score) {
                AiCandMove tmp = blue_cands[i];
                blue_cands[i] = blue_cands[j];
                blue_cands[j] = tmp;
            }
        }
    }

    int max_r = opt_ai_hard ? (red_cnt < 36 ? red_cnt : 36) : (red_cnt < 14 ? red_cnt : 14);
    int max_b = opt_ai_hard ? (blue_cnt < 12 ? blue_cnt : 12) : (blue_cnt < 5 ? blue_cnt : 5);
    int rand_spread = opt_ai_hard ? 16 : 95;

    int best_score = -2147483647;

    for (int i = 0; i < max_r; i++) {
        AiCandMove rm = red_cands[i];
        int sim_b[BOARD_SIZE][BOARD_SIZE];

        if (max_b == 0) {
            simulate_sync_pair(board, -1, -1, -1, -1, rm.x1, rm.y1, rm.x2, rm.y2, sim_b);
            int sc = evaluate_sim_board(sim_b) + (rand() % rand_spread);
            if (*ax1 == -1 || sc > best_score) {
                best_score = sc;
                *ax1 = rm.x1; *ay1 = rm.y1; *ax2 = rm.x2; *ay2 = rm.y2;
            }
            continue;
        }

        int worst_sc = 2147483647;
        long long sum_sc = 0;

        for (int j = 0; j < max_b; j++) {
            AiCandMove bm = blue_cands[j];
            simulate_sync_pair(board, bm.x1, bm.y1, bm.x2, bm.y2, rm.x1, rm.y1, rm.x2, rm.y2, sim_b);
            int ev = evaluate_sim_board(sim_b);
            if (ev < worst_sc) worst_sc = ev;
            sum_sc += ev;
        }

        int avg_sc = (int)(sum_sc / max_b);
        int total_sc = opt_ai_hard
            ? ((worst_sc * 65 + avg_sc * 35) / 100) + (rand() % rand_spread)
            : avg_sc + (rand() % rand_spread);

        if (*ax1 == -1 || total_sc > best_score) {
            best_score = total_sc;
            *ax1 = rm.x1; *ay1 = rm.y1; *ax2 = rm.x2; *ay2 = rm.y2;
        }
    }
}

void init_game() {
    int start_pos[8][8] = {
        {-4,-2,-3,-5,-6,-3,-2,-4},
        {-1,-1,-1,-1,-1,-1,-1,-1},
        { 0, 0, 0, 0, 0, 0, 0, 0},
        { 0, 0, 0, 0, 0, 0, 0, 0},
        { 0, 0, 0, 0, 0, 0, 0, 0},
        { 0, 0, 0, 0, 0, 0, 0, 0},
        { 1, 1, 1, 1, 1, 1, 1, 1},
        { 4, 2, 3, 5, 6, 3, 2, 4}
    };
    memcpy(board, start_pos, sizeof(board));
    memset(moved, 0, sizeof(moved));
    memset(valid_moves, 0, sizeof(valid_moves));
    memset(dead_blue, 0, sizeof(dead_blue));
    memset(dead_red, 0, sizeof(dead_red));
    dead_blue_cnt = 0;
    dead_red_cnt = 0;

    sel_x = -1; sel_y = -1;
    last_px1 = last_py1 = last_px2 = last_py2 = -1;
    last_ax1 = last_ay1 = last_ax2 = last_ay2 = -1;
    ep_red_x = ep_red_y = -1;
    ep_blue_x = ep_blue_y = -1;

    halfmove_clock = 0;
    game_over = 0;
    promo_active = 0;
    promo_x = -1; promo_y = -1;
    hist_len = 0;
    notation_cnt = 0;
    notation_scroll = 0;
    hide_gameover_modal = 0;
    hs_phase = 0;
    hs_bx1 = hs_by1 = hs_bx2 = hs_by2 = -1;
    my_move_ready = 0;
    opp_move_ready = 0;

    strcpy(result_title, "");
    strcpy(result_detail, "");
    strcpy(status_text, "YOUR TURN: SELECT BLUE PIECE");
}

void evaluate_endgame_and_checks(const char* base_msg) {
    int blue_king = 0, red_king = 0;
    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            if (board[y][x] == 6) blue_king = 1;
            if (board[y][x] == -6) red_king = 1;
        }
    }

    if (!blue_king && !red_king) {
        game_over = 1;
        play_sfx(SND_LOSE);
        strcpy(result_title, "DRAW!");
        strcpy(result_detail, "BOTH KINGS DESTROYED IN CLASH");
        sprintf(status_text, "DRAW! BOTH KINGS DESTROYED!");
        return;
    } else if (!red_king) {
        game_over = 1;
        play_sfx(SND_WIN);
        strcpy(result_title, "VICTORY!");
        strcpy(result_detail, "CHECKMATE ON RED KING");
        sprintf(status_text, "VICTORY! RED KING DESTROYED!");
        return;
    } else if (!blue_king) {
        game_over = 1;
        play_sfx(SND_LOSE);
        strcpy(result_title, "DEFEAT!");
        strcpy(result_detail, "CHECKMATE ON BLUE KING");
        sprintf(status_text, "DEFEAT! BLUE KING LOST!");
        return;
    }

    int blue_check = is_king_in_check(board, 1);
    int red_check  = is_king_in_check(board, -1);

    if (blue_check && red_check) {
        play_sfx(SND_CHECK);
        sprintf(status_text, "DOUBLE CHECK! BOTH KINGS IN DANGER!");
        return;
    }

    int blue_moves = has_any_legal_move(1);
    int red_moves  = has_any_legal_move(-1);

    if (blue_check && !blue_moves) {
        game_over = 1;
        play_sfx(SND_LOSE);
        strcpy(result_title, "DEFEAT!");
        strcpy(result_detail, "CHECKMATE - NO LEGAL ESCAPE");
        sprintf(status_text, "CHECKMATE! BLUE KING TRAPPED!");
    } else if (red_check && !red_moves) {
        game_over = 1;
        play_sfx(SND_WIN);
        strcpy(result_title, "VICTORY!");
        strcpy(result_detail, "CHECKMATE ON RED KING");
        sprintf(status_text, "CHECKMATE! RED KING TRAPPED!");
    } else if (!blue_moves || !red_moves) {
        game_over = 1;
        play_sfx(SND_LOSE);
        strcpy(result_title, "DRAW!");
        strcpy(result_detail, "STALEMATE - NO LEGAL MOVES");
        sprintf(status_text, "STALEMATE! NO LEGAL MOVES LEFT!");
    } else if (halfmove_clock >= 50) {
        game_over = 1;
        play_sfx(SND_LOSE);
        strcpy(result_title, "DRAW!");
        strcpy(result_detail, "50-MOVE RULE REACHED");
        sprintf(status_text, "DRAW! 50-MOVE RULE!");
    } else {
        int repeats = 1;
        for (int i = 0; i < hist_len; i++) {
            if (memcmp(history[i].board, board, sizeof(board)) == 0) {
                repeats++;
            }
        }
        if (repeats >= 3) {
            game_over = 1;
            play_sfx(SND_LOSE);
            strcpy(result_title, "DRAW!");
            strcpy(result_detail, "THREEFOLD POSITION REPETITION");
            sprintf(status_text, "DRAW! THREEFOLD REPETITION!");
            return;
        }

        if (blue_check) {
            play_sfx(SND_CHECK);
            sprintf(status_text, "CHECK! PROTECT YOUR KING!");
        } else if (red_check) {
            play_sfx(SND_CHECK);
            sprintf(status_text, "CHECK ON RED KING!");
        } else {
            strcpy(status_text, base_msg);
        }
    }
}

int build_slide_path(int piece, int x1, int y1, int x2, int y2, int path[16][2]) {
    int type = abs(piece);
    int len = 0;
    path[len][0] = x1; path[len][1] = y1; len++;

    if (type == 2) {
        path[len][0] = x2; path[len][1] = y2; len++;
        return len;
    }

    int dx = (x2 > x1) ? 1 : (x2 < x1 ? -1 : 0);
    int dy = (y2 > y1) ? 1 : (y2 < y1 ? -1 : 0);
    int cx = x1, cy = y1;
    while (cx != x2 || cy != y2) {
        cx += dx;
        cy += dy;
        path[len][0] = cx;
        path[len][1] = cy;
        len++;
        if (len >= 15) break;
    }
    return len;
}

void resolve_turn_explicit(int px1, int py1, int px2, int py2, int ax1, int ay1, int ax2, int ay2) {
    push_history();

    last_px1 = px1; last_py1 = py1; last_px2 = px2; last_py2 = py2;
    last_ax1 = ax1; last_ay1 = ay1; last_ax2 = ax2; last_ay2 = ay2;

    int p_piece = board[py1][px1];
    int a_piece = (ax1 != -1) ? board[ay1][ax1] : 0;

    int prev_ep_red_x = ep_red_x, prev_ep_red_y = ep_red_y;
    int prev_ep_blue_x = ep_blue_x, prev_ep_blue_y = ep_blue_y;
    ep_red_x = ep_red_y = -1;
    ep_blue_x = ep_blue_y = -1;

    // Снимаем обе ходящие фигуры с исходных клеток
    board[py1][px1] = 0;
    moved[py1][px1] = 1;
    if (ax1 != -1) {
        board[ay1][ax1] = 0;
        moved[ay1][ax1] = 1;
    }

    // Рокировка (перемещение ладей)
    int p_castled = 0, a_castled = 0;
    if (p_piece == 6 && abs(px2 - px1) == 2) {
        p_castled = 1;
        if (px2 == 6) { board[7][7] = 0; board[7][5] = 4; moved[7][5] = 1; }
        if (px2 == 2) { board[7][0] = 0; board[7][3] = 4; moved[7][3] = 1; }
    }
    if (a_piece == -6 && ax1 != -1 && abs(ax2 - ax1) == 2) {
        a_castled = 1;
        if (ax2 == 6) { board[0][7] = 0; board[0][5] = -4; moved[0][5] = 1; }
        if (ax2 == 2) { board[0][0] = 0; board[0][3] = -4; moved[0][3] = 1; }
    }

    // Взятие на проходе
    int p_cap = 0, a_cap = 0;
    int ep_happened = 0;
    if (p_piece == 1 && px2 == prev_ep_red_x && py2 == prev_ep_red_y) {
        if (board[py2 + 1][px2] == -1) {
            add_dead(board[py2 + 1][px2]);
            board[py2 + 1][px2] = 0;
            ep_happened = 1;
            p_cap = 1;
        }
    }
    if (a_piece == -1 && ax2 == prev_ep_blue_x && ay2 == prev_ep_blue_y) {
        if (board[ay2 - 1][ax2] == 1) {
            add_dead(board[ay2 - 1][ax2]);
            board[ay2 - 1][ax2] = 0;
            ep_happened = 1;
            a_cap = 1;
        }
    }

    char msg_buf[160] = "SYNCHRONIZED MOVE COMPLETE.";
    int sfx_type = SND_MOVE;

    int p_path[16][2], a_path[16][2];
    int p_len = build_slide_path(p_piece, px1, py1, px2, py2, p_path);
    int a_len = (ax1 != -1) ? build_slide_path(a_piece, ax1, ay1, ax2, ay2, a_path) : 0;

    // Нельзя вставать на клетку, где неподвижно стоит Король (останавливаемся перед ним)
    int p_fx = px2, p_fy = py2;
    int a_fx = ax2, a_fy = ay2;
    if (abs(board[p_fy][p_fx]) == 6) {
        if (p_len >= 2) { p_fx = p_path[p_len - 2][0]; p_fy = p_path[p_len - 2][1]; }
        else { p_fx = px1; p_fy = py1; }
        p_len = build_slide_path(p_piece, px1, py1, p_fx, p_fy, p_path);
    }
    if (ax1 != -1 && abs(board[a_fy][a_fx]) == 6) {
        if (a_len >= 2) { a_fx = a_path[a_len - 2][0]; a_fy = a_path[a_len - 2][1]; }
        else { a_fx = ax1; a_fy = ay1; }
        a_len = build_slide_path(a_piece, ax1, ay1, a_fx, a_fy, a_path);
    }

    int clash_found = 0;
    int clash_x = p_fx, clash_y = p_fy;
    int is_mid_air = 0;
    int is_mutual_capture = 0;

    int pw = abs(p_piece);
    int aw = abs(a_piece);

    if (ax1 != -1) {
        // 1. Встречный обмен стартовыми клетками (head-on)
        if (p_fx == ax1 && p_fy == ay1 && a_fx == px1 && a_fy == py1) {
            clash_found = 1;
            is_mutual_capture = 1;
        }
        // 2. Обе фигуры пришли на одну и ту же конечную клетку
        else if (p_fx == a_fx && p_fy == a_fy) {
            clash_found = 1;
            clash_x = p_fx; clash_y = p_fy;
            is_mid_air = 0;
        }
        // 3. Пересечение траекторий скользящих фигур на промежуточной клетке или встречном отрезке
        else {
            for (int i = 1; i < p_len && !clash_found; i++) {
                for (int j = 1; j < a_len; j++) {
                    if (p_path[i][0] == a_path[j][0] && p_path[i][1] == a_path[j][1]) {
                        clash_found = 1;
                        clash_x = p_path[i][0];
                        clash_y = p_path[i][1];
                        is_mid_air = 1;
                        break;
                    }
                    if (p_path[i][0] == a_path[j - 1][0] && p_path[i][1] == a_path[j - 1][1] &&
                        p_path[i - 1][0] == a_path[j][0] && p_path[i - 1][1] == a_path[j][1]) {
                        clash_found = 1;
                        clash_x = p_path[i][0];
                        clash_y = p_path[i][1];
                        is_mid_air = 1;
                        break;
                    }
                }
            }
        }
    }

    int not_px2 = p_fx, not_py2 = p_fy;
    int not_ax2 = a_fx, not_ay2 = a_fy;

    if (ax1 == -1) {
        clash_found = 0;
        not_ax2 = -1; not_ay2 = -1;
        if (board[p_fy][p_fx] != 0 && abs(board[p_fy][p_fx]) != 6) {
            add_dead(board[p_fy][p_fx]); sfx_type = SND_CLASH; p_cap = 1;
        }
        board[p_fy][p_fx] = p_piece;
        moved[p_fy][p_fx] = 1;
        sprintf(msg_buf, "AI HAS NO MOVES! BLUE ADVANCES.");
    } else if (is_mutual_capture) {
        sfx_type = SND_CLASH;
        if (pw == 6 && aw == 6) {
            board[py1][px1] = p_piece;
            board[ay1][ax1] = a_piece;
            not_px2 = px1; not_py2 = py1;
            not_ax2 = ax1; not_ay2 = ay1;
            sprintf(msg_buf, "KINGS STANDOFF! CANNOT COLLIDE!");
        } else if (pw == 6) {
            // Синий Король бьёт незащищённую фигуру на соседней клетке (ax1, ay1),
            // а та пыталась пойти на (px1, py1): Король уничтожает фигуру и занимает её клетку!
            add_dead(a_piece);
            p_cap = 1;
            board[p_fy][p_fx] = p_piece;
            moved[p_fy][p_fx] = 1;
            not_ax2 = ax1; not_ay2 = ay1;
            sprintf(msg_buf, "KING CAPTURED ATTACKING PIECE!");
        } else if (aw == 6) {
            // Красный Король бьёт незащищённую синюю фигуру на (px1, py1)
            add_dead(p_piece);
            a_cap = 1;
            board[a_fy][a_fx] = a_piece;
            moved[a_fy][a_fx] = 1;
            not_px2 = px1; not_py2 = py1;
            sprintf(msg_buf, "RED KING CAPTURED ATTACKING PIECE!");
        } else {
            // Обычные фигуры пошли на взаимное взятие друг друга — обе уничтожаются
            add_dead(p_piece);
            add_dead(a_piece);
            p_cap = 1; a_cap = 1;
            sprintf(msg_buf, "MUTUAL CAPTURE! BOTH PIECES ELIMINATED!");
        }
    } else if (clash_found) {
        sfx_type = SND_CLASH;

        if (pw == 6 && aw == 6) {
            board[py1][px1] = p_piece;
            board[ay1][ax1] = a_piece;
            not_px2 = px1; not_py2 = py1;
            not_ax2 = ax1; not_ay2 = ay1;
            sprintf(msg_buf, "KINGS STANDOFF! CANNOT COLLIDE!");
        } else if (pw == 6) {
            int red_prot = is_square_attacked(board, clash_x, clash_y, -1);
            if (!red_prot && !(clash_x == px1 && clash_y == py1)) {
                add_dead(a_piece);
                p_cap = 1;
                if (board[clash_y][clash_x] != 0 && abs(board[clash_y][clash_x]) != 6) add_dead(board[clash_y][clash_x]);
                board[clash_y][clash_x] = p_piece;
                moved[clash_y][clash_x] = 1;
                not_px2 = clash_x; not_py2 = clash_y;
                not_ax2 = clash_x; not_ay2 = clash_y;
                sprintf(msg_buf, "KING CAPTURED UNDEFENDED PIECE!");
            } else {
                board[py1][px1] = p_piece;
                not_px2 = px1; not_py2 = py1;
                int rx = (clash_x == px1 && clash_y == py1) ? ax1 : clash_x;
                int ry = (clash_x == px1 && clash_y == py1) ? ay1 : clash_y;
                if (board[ry][rx] != 0 && abs(board[ry][rx]) != 6) add_dead(board[ry][rx]);
                board[ry][rx] = a_piece;
                moved[ry][rx] = 1;
                not_ax2 = rx; not_ay2 = ry;
                sprintf(msg_buf, "KING STEPPED BACK! PIECE PROTECTED!");
            }
        } else if (aw == 6) {
            int blue_prot = is_square_attacked(board, clash_x, clash_y, 1);
            if (!blue_prot && !(clash_x == ax1 && clash_y == ay1)) {
                add_dead(p_piece);
                a_cap = 1;
                if (board[clash_y][clash_x] != 0 && abs(board[clash_y][clash_x]) != 6) add_dead(board[clash_y][clash_x]);
                board[clash_y][clash_x] = a_piece;
                moved[clash_y][clash_x] = 1;
                not_px2 = clash_x; not_py2 = clash_y;
                not_ax2 = clash_x; not_ay2 = clash_y;
                sprintf(msg_buf, "RED KING CAPTURED UNDEFENDED PIECE!");
            } else {
                board[ay1][ax1] = a_piece;
                not_ax2 = ax1; not_ay2 = ay1;
                int bx = (clash_x == ax1 && clash_y == ay1) ? px1 : clash_x;
                int by = (clash_x == ax1 && clash_y == ay1) ? py1 : clash_y;
                if (board[by][bx] != 0 && abs(board[by][bx]) != 6) add_dead(board[by][bx]);
                board[by][bx] = p_piece;
                moved[by][bx] = 1;
                not_px2 = bx; not_py2 = by;
                sprintf(msg_buf, "RED KING STEPPED BACK! PIECE PROTECTED!");
            }
        } else {
            not_px2 = clash_x; not_py2 = clash_y;
            not_ax2 = clash_x; not_ay2 = clash_y;

            if (pw > aw) {
                add_dead(a_piece);
                p_cap = 1;
                if (board[clash_y][clash_x] != 0 && abs(board[clash_y][clash_x]) != 6) add_dead(board[clash_y][clash_x]);
                board[clash_y][clash_x] = p_piece;
                moved[clash_y][clash_x] = 1;
                sprintf(msg_buf, is_mid_air ? "INTERCEPT! BLUE CRUSHED RED!" : "CLASH! BLUE CRUSHED RED!");
            } else if (aw > pw) {
                add_dead(p_piece);
                a_cap = 1;
                if (board[clash_y][clash_x] != 0 && abs(board[clash_y][clash_x]) != 6) add_dead(board[clash_y][clash_x]);
                board[clash_y][clash_x] = a_piece;
                moved[clash_y][clash_x] = 1;
                sprintf(msg_buf, is_mid_air ? "INTERCEPT! RED CRUSHED BLUE!" : "CLASH! RED CRUSHED BLUE!");
            } else {
                add_dead(p_piece);
                add_dead(a_piece);
                p_cap = 1; a_cap = 1;
                if (board[clash_y][clash_x] != 0 && abs(board[clash_y][clash_x]) != 6) add_dead(board[clash_y][clash_x]);
                board[clash_y][clash_x] = 0;
                sprintf(msg_buf, "EQUAL CLASH! BOTH PIECES DESTROYED!");
            }
        }
    } else {
        if (board[p_fy][p_fx] != 0 && abs(board[p_fy][p_fx]) != 6) {
            add_dead(board[p_fy][p_fx]);
            sfx_type = SND_CLASH;
            p_cap = 1;
        }
        if (ax1 != -1 && board[a_fy][a_fx] != 0 && abs(board[a_fy][a_fx]) != 6) {
            add_dead(board[a_fy][a_fx]);
            sfx_type = SND_CLASH;
            a_cap = 1;
        }

        board[p_fy][p_fx] = p_piece;
        moved[p_fy][p_fx] = 1;
        if (ax1 != -1) {
            board[a_fy][a_fx] = a_piece;
            moved[a_fy][a_fx] = 1;
        }

        if (p_castled || a_castled) { sprintf(msg_buf, "CASTLING EXECUTED!"); sfx_type = SND_PROMO; }
        else if (ep_happened) { sprintf(msg_buf, "EN PASSANT CAPTURE!"); sfx_type = SND_CLASH; }
    }

    int any_capture = (p_cap || a_cap);
    if (any_capture || abs(p_piece) == 1 || abs(a_piece) == 1) halfmove_clock = 0;
    else halfmove_clock++;

    play_sfx(sfx_type);

    if (p_piece == 1 && py1 == 6 && py2 == 4 && board[4][px2] == 1) {
        ep_blue_x = px2; ep_blue_y = 5;
    }
    if (a_piece == -1 && ay1 == 1 && ay2 == 3 && board[3][ax2] == -1) {
        ep_red_x = ax2; ep_red_y = 2;
    }

    int red_promoted = 0;
    for (int x = 0; x < BOARD_SIZE; x++) {
        if (board[7][x] == -1) {
            board[7][x] = -5;
            red_promoted = 1;
        }
    }

    for (int x = 0; x < BOARD_SIZE; x++) {
        if (board[0][x] == 1) {
            promo_active = 1;
            promo_x = x;
            promo_y = 0;
            play_sfx(SND_PROMO);
            record_turn_notation(
                p_piece, px1, py1, not_px2, not_py2, p_cap, p_castled, 0,
                a_piece, ax1, ay1, not_ax2, not_ay2, a_cap, a_castled, 0,
                clash_found
            );
            sprintf(status_text, "PROMOTION! CHOOSE PIECE: Q, R, B, N");
            return;
        }
    }

    evaluate_endgame_and_checks(msg_buf);

    // Определяем точный знак шаха (+) или мата (#) для той стороны, которая его объявила
    char p_suf = 0, a_suf = 0;
    int b_chk = is_king_in_check(board, 1);
    int r_chk = is_king_in_check(board, -1);
    if (r_chk) p_suf = (game_over && strcmp(result_title, "VICTORY!") == 0) ? '#' : '+';
    if (b_chk) a_suf = (game_over && strcmp(result_title, "DEFEAT!") == 0)  ? '#' : '+';

    record_turn_notation(
        p_piece, px1, py1, not_px2, not_py2, p_cap, p_castled, p_suf,
        a_piece, ax1, ay1, not_ax2, not_ay2, a_cap, a_castled, a_suf,
        clash_found
    );
    if (red_promoted && notation_cnt > 0) {
        int l = (int)strlen(notation_log[notation_cnt - 1]);
        if (l < 24) {
            strcat(notation_log[notation_cnt - 1], "=Q");
        }
    }
}

void resolve_turn(int px1, int py1, int px2, int py2) {
    int ax1, ay1, ax2, ay2;
    pick_ai_move(&ax1, &ay1, &ax2, &ay2);
    resolve_turn_explicit(px1, py1, px2, py2, ax1, ay1, ax2, ay2);
}

void draw_sprite_scaled(HDC hdc, int ox, int oy, int scale, int piece) {
    int idx = abs(piece) - 1;
    if (idx < 0 || idx > 5) return;

    const ColorTheme *th = &COLOR_THEMES[opt_color_theme];
    HBRUSH hMain = CreateSolidBrush(piece > 0 ? th->p_main : th->e_main);
    HBRUSH hHi   = CreateSolidBrush(piece > 0 ? th->p_hi   : th->e_hi);
    HBRUSH hSh   = CreateSolidBrush(piece > 0 ? th->p_sh   : th->e_sh);
    HBRUSH hOut  = CreateSolidBrush(COL_OUTLINE);

    

        // Автовыравнивание нижней базовой линии любого спрайта на эталонную строку 13 (без скачков по вертикали)
    int bottom_row = 13;
    for (int rr = 15; rr >= 0; rr--) {
        const char* check_line = (opt_piece_style > 0 && opt_piece_style < total_piece_sets)
            ? extra_sprites[opt_piece_style][idx][rr]
            : SPRITES[idx][rr];
        int has_px = 0;
        for (int cc = 0; cc < 16; cc++) {
            if (check_line[cc] != '.') { has_px = 1; break; }
        }
        if (has_px) { bottom_row = rr; break; }
    }
    int y_align_shift = (13 - bottom_row) * scale;
    oy += y_align_shift;

for (int r = 0; r < 16; r++) {
        for (int c = 0; c < 16; c++) {
            char ch = (opt_piece_style > 0 && opt_piece_style < total_piece_sets) ? extra_sprites[opt_piece_style][idx][r][c] : SPRITES[idx][r][c];
            if (ch == '.') continue;

            HBRUSH b = hOut;
            if (ch == 'X') b = hMain;
            else if (ch == 'H') b = hHi;
            else if (ch == 'S') b = hSh;

            RECT rcPix = {
                ox + c * scale,
                oy + r * scale,
                ox + (c + 1) * scale,
                oy + (r + 1) * scale
            };
            FillRect(hdc, &rcPix, b);
        }
    }

    DeleteObject(hMain);
    DeleteObject(hHi);
    DeleteObject(hSh);
    DeleteObject(hOut);
}

void draw_pixel_piece(HDC hdc, int px, int py, int piece) {
    int scale = 3;
    int ox = px + (CELL_SIZE - 16 * scale) / 2;
    int oy = py + (CELL_SIZE - 16 * scale) / 2;
    draw_sprite_scaled(hdc, ox, oy, scale, piece);
}

void draw_retro_button(HDC hdc, RECT rc, const char* text, COLORREF bg_col, COLORREF border_col) {
    HBRUSH bg = CreateSolidBrush(bg_col);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    HPEN pen = CreatePen(PS_SOLID, 2, border_col);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    DeleteObject(pen);

    int h = rc.bottom - rc.top;
    int sc = (h >= 44) ? 3 : 2;
    if (pixel_text_width(text, sc) > (rc.right - rc.left - 12)) sc = 2;
    draw_pixel_text_centered(hdc, rc, sc, RGB(248, 250, 255), 1, text);
}


#include <math.h>

// Пиксельный шрифт 7x7 для логотипа SYNCHESS (в стиле спрайтов игры)
const char* LOGO_GLYPHS[6][7] = {
    // 0: S
    {
        ".HHHHH.",
        "HXXXXX.",
        "HXXXX..",
        ".HHHHH.",
        "..XXXXS",
        ".XXXXXS",
        "SSSSSS."
    },
    // 1: Y
    {
        "HX...XH",
        "HX...XH",
        ".HX.XH.",
        "..HXS..",
        "..XXS..",
        "..XXS..",
        "..SSS.."
    },
    // 2: N
    {
        "HX...XH",
        "HHX..XH",
        "HXHX.XH",
        "HX.XHXH",
        "HX..XHS",
        "HX...XS",
        "SS...SS"
    },
    // 3: C
    {
        ".HHHHH.",
        "HXXXXXS",
        "HX.....",
        "HX.....",
        "HX.....",
        "HXXXXXS",
        ".SSSSS."
    },
    // 4: H
    {
        "HX...XH",
        "HX...XH",
        "HXXXXXS",
        "HHHHHXS",
        "HX...XS",
        "HX...XS",
        "SS...SS"
    },
    // 5: E
    {
        "HHHHHHS",
        "HX.....",
        "HXXXX..",
        "HHHHX..",
        "HX.....",
        "HXXXXXS",
        "SSSSSSS"
    }
};

void draw_pixel_logo_word(HDC hdc, int base_x, int base_y, int scale, int tick) {
    // S(0) Y(1) N(2) C(3) H(4) E(5) S(0) S(0)
    int word[8] = {0, 1, 2, 3, 4, 5, 0, 0};
    HBRUSH hOut  = CreateSolidBrush(COL_OUTLINE);
    HBRUSH hShad = CreateSolidBrush(RGB(20, 32, 65));

    for (int i = 0; i < 8; i++) {
        // Волновая демосценовая синусоида по буквам
        int wave_y = (int)(sin(tick * 0.09 + i * 0.55) * 9.0);
        int gx = base_x + i * (8 * scale);
        int gy = base_y + wave_y;

        // Перелив строго в фирменных цветах синих и красных фигур (без жёлтого)
        int phase = (tick / 5 + i * 3) % 16;
        COLORREF cMain = (phase < 8) ? COL_ENEMY    : COL_PLAYER;
        COLORREF cHi   = (phase < 8) ? COL_ENEMY_HI : COL_PLAYER_HI;
        COLORREF cSh   = (phase < 8) ? COL_ENEMY_SH : COL_PLAYER_SH;

        HBRUSH hMain = CreateSolidBrush(cMain);
        HBRUSH hHi   = CreateSolidBrush(cHi);
        HBRUSH hSh   = CreateSolidBrush(cSh);

        int g_idx = word[i];
        // Тень логотипа
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 7; c++) {
                if (LOGO_GLYPHS[g_idx][r][c] != '.') {
                    RECT rcS = {
                        gx + c * scale + 5,
                        gy + r * scale + 5,
                        gx + (c + 1) * scale + 5,
                        gy + (r + 1) * scale + 5
                    };
                    FillRect(hdc, &rcS, hShad);
                }
            }
        }
        // Тёмная обводка
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 7; c++) {
                if (LOGO_GLYPHS[g_idx][r][c] != '.') {
                    RECT rcO = {
                        gx + c * scale - 2,
                        gy + r * scale - 2,
                        gx + (c + 1) * scale + 2,
                        gy + (r + 1) * scale + 2
                    };
                    FillRect(hdc, &rcO, hOut);
                }
            }
        }
        // Основной пиксель буквы
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 7; c++) {
                char ch = LOGO_GLYPHS[g_idx][r][c];
                if (ch == '.') continue;
                HBRUSH b = (ch == 'H') ? hHi : ((ch == 'S') ? hSh : hMain);
                RECT rcP = {
                    gx + c * scale,
                    gy + r * scale,
                    gx + (c + 1) * scale,
                    gy + (r + 1) * scale
                };
                FillRect(hdc, &rcP, b);
            }
        }

        DeleteObject(hMain);
        DeleteObject(hHi);
        DeleteObject(hSh);
    }

    DeleteObject(hOut);
    DeleteObject(hShad);
}

void draw_copper_bar(HDC hdc, int cy, int half_h, int r_base, int g_base, int b_base) {
    for (int dy = -half_h; dy <= half_h; dy++) {
        double k = 1.0 - (double)abs(dy) / (double)(half_h + 1);
        int rr = (int)(r_base * k);
        int gg = (int)(g_base * k);
        int bb = (int)(b_base * k);
        HBRUSH br = CreateSolidBrush(RGB(rr, gg, bb));
        RECT line = {0, cy + dy, 800, cy + dy + 1};
        FillRect(hdc, &line, br);
        DeleteObject(br);
    }
}

typedef struct {
    int x, y;
    int scale;
    int piece;
    int hop_y;
    int shadow_w;
    int trail_dx;
    int trail_dy;
} SplashActor;

void draw_splash(HDC hdc) {
    int W = 800;
    int H = 665;
    int cx = W / 2;
    int horizon_y = 350;
    int floor_bot = H;

    // 1. Ночное звёздное небо во всю ширину без краевых отступов
    RECT sky = {0, 0, W, horizon_y};
    HBRUSH brSky = CreateSolidBrush(RGB(10, 13, 22));
    FillRect(hdc, &sky, brSky);
    DeleteObject(brSky);

    for (int i = 0; i < 65; i++) {
        unsigned int h1 = (unsigned int)(i * 2654435761u);
        unsigned int h2 = (unsigned int)((i + 17) * 1597334677u);
        int sx = (int)((h1 + (unsigned int)(splash_ticks * (1 + (i % 3)))) % (unsigned int)W);
        int sy = (int)(h2 % (unsigned int)(horizon_y - 16)) + 8;
        int tw = (splash_ticks / 7 + i * 5) % 12;
        if (tw < 4) continue;
        HBRUSH brSt = CreateSolidBrush(tw > 9 ? RGB(175, 200, 245) : RGB(75, 92, 135));
        RECT rSt = {sx, sy, sx + (tw > 9 ? 3 : 2), sy + (tw > 9 ? 3 : 2)};
        FillRect(hdc, &rSt, brSt);
        DeleteObject(brSt);
    }

    // 2. Плавный перспективный шахматный пол до самых краёв окна (0..800)
    const BoardTheme *bt = &BOARD_THEMES[opt_board_theme];
    HBRUSH brL = CreateSolidBrush(bt->light);
    HBRUSH brD = CreateSolidBrush(bt->dark);

    double speed = splash_ticks * 0.09;
    for (int y = horizon_y; y < floor_bot; y++) {
        double depth = (double)(y - horizon_y + 18) / (double)(floor_bot - horizon_y + 18);
        double z = 1.0 / depth;
        int row_idx = (int)(z * 3.2 + speed);
        double tile_w = 14.0 + depth * 92.0;

        int half_cols = (int)((W / 2.0) / tile_w) + 3;
        for (int c = -half_cols; c <= half_cols; c++) {
            int x1 = cx + (int)(c * tile_w);
            int x2 = cx + (int)((c + 1) * tile_w);
            if (x2 < 0 || x1 > W) continue;
            if (x1 < 0) x1 = 0;
            if (x2 > W) x2 = W;
            RECT cell = {x1, y, x2, y + 1};
            int is_light = ((c + row_idx) & 1) == 0;
            FillRect(hdc, &cell, is_light ? brL : brD);
        }
    }
    DeleteObject(brL);
    DeleteObject(brD);



    // 3. Все фигуры выходят из глубины перспективы (от линии горизонта):
    //    - часть свободно мчится прямо на зрителя за нижний край экрана
    //    - часть сталкивается друг с другом и разлетается в стороны по дуге
    SplashActor actors[24];
    int actor_cnt = 0;

    typedef struct {
        int cx, cy;
        int alpha;
    } SparkBurst;
    SparkBurst bursts[8];
    int burst_cnt = 0;

    // 3A. Свободные фигуры (4 независимых потока), выходящие с горизонта и уходящие прямо на зрителя
    for (int r = 0; r < 4; r++) {
        int r_cycle = 95 + r * 19;
        int rt = (splash_ticks + r * 31) % r_cycle;
        int r_id = (splash_ticks + r * 31) / r_cycle;
        unsigned int rseed = (unsigned int)((r_id * 193 + r * 613) * 2654435761u);

        int piece = (1 + (int)((rseed >> 8) % 5u)) * ((r % 2 == 0) ? 1 : -1);
        int start_offset = (int)(rseed % 240u) - 120; // точка появления на горизонте

        // t от 0 (горизонт) до 1000 (уходит за нижний край на зрителя)
        int t = (rt * 1000) / r_cycle;
        int persp = (t * t) / 1000;
        int ay = horizon_y + 4 + (persp * (floor_bot - horizon_y + 75)) / 1000;
        int ax = cx + start_offset + (start_offset * persp * 2) / 1000;
        int sc = 1 + (persp * 4) / 850;
        if (sc > 5) sc = 5;

        int hop = (abs(piece) == 2) ? (abs(((rt % 16) - 8)) * (sc + 1)) / 2 : (((rt / 5) % 2) * 2);
        if (actor_cnt < 22) {
            actors[actor_cnt++] = (SplashActor){ax, ay, sc, piece, hop, sc * 11, 0, -4};
        }
    }

    // 3B. Стычки пар фигур: обе появляются у горизонта, сближаются в перспективе, сталкиваются и разлетаются в стороны
    for (int e = 0; e < 4; e++) {
        int cycle = 128 + e * 21;
        int local_t = (splash_ticks + e * 53) % cycle;
        int round_id = (splash_ticks + e * 53) / cycle;

        unsigned int seed = (unsigned int)((round_id * 149 + e * 881) * 2654435761u);
        int target_x = cx + (int)(seed % 380u) - 190;
        int target_z = 360 + (int)((seed >> 8) % 440u); // глубина столкновения
        int target_y = horizon_y + 12 + (target_z * (floor_bot - horizon_y - 24)) / 1000;

        int b_piece = 1 + (int)((seed >> 16) % 5u);
        int r_piece = -(1 + (int)((seed >> 20) % 5u));

        // Обе фигуры обязательно стартуют с линии горизонта (z = 0)
        int b_horiz_x = cx + (int)((seed >> 3) % 260u) - 180;
        int r_horiz_x = cx + (int)((seed >> 11) % 260u) - 80;
        if (r_horiz_x - b_horiz_x < 70) {
            b_horiz_x -= 45;
            r_horiz_x += 45;
        }

        int impact_t = (cycle * 60) / 100;

        if (local_t < impact_t) {
            int p = (local_t * 1000) / impact_t;
            int persp = (p * p) / 1000;
            int cur_z = (target_z * persp) / 1000;
            int cur_y = horizon_y + 4 + (cur_z * (floor_bot - horizon_y - 20)) / 1000;
            int sc = 1 + (cur_z * 3) / 850;
            if (sc > 4) sc = 4;

            int bx = b_horiz_x + ((target_x - b_horiz_x) * p) / 1000;
            int rx = r_horiz_x + ((target_x - r_horiz_x) * p) / 1000;

            int hop_b = (b_piece == 2) ? (abs(((local_t % 16) - 8)) * 2) : (((local_t / 5) % 2) * 2);
            int hop_r = (abs(r_piece) == 2) ? (abs((((local_t + 5) % 16) - 8)) * 2) : ((((local_t + 2) / 5) % 2) * 2);

            if (actor_cnt < 22) {
                actors[actor_cnt++] = (SplashActor){bx, cur_y, sc, b_piece, hop_b, sc * 10, -8, -3};
                actors[actor_cnt++] = (SplashActor){rx, cur_y, sc, r_piece, hop_r, sc * 10,  8, -3};
            }
        } else {
            // Столкновение и разлёт в стороны по дуге за края экрана
            int post = local_t - impact_t;
            if (post < 14 && burst_cnt < 8) {
                bursts[burst_cnt++] = (SparkBurst){target_x, target_y - 16, post};
            }

            int base_sc = 1 + (target_z * 3) / 850;
            if (base_sc > 4) base_sc = 4;

            int bx = target_x - post * 15;
            int by = target_y - (post * 11 - (post * post) / 3);

            int rx = target_x + post * 15;
            int ry = target_y - (post * 11 - (post * post) / 3);

            if (bx > -90 && bx < W + 90 && by > 30 && by < floor_bot + 70 && actor_cnt < 24) {
                actors[actor_cnt++] = (SplashActor){bx, by, base_sc, b_piece, 0, 0, 12, -6};
            }
            if (rx > -90 && rx < W + 90 && ry > 30 && ry < floor_bot + 70 && actor_cnt < 24) {
                actors[actor_cnt++] = (SplashActor){rx, ry, base_sc, r_piece, 0, 0, -12, -6};
            }
        }
    }

    // Сортировка по глубине Y (дальние рисуются первыми, ближние — поверх)
    for (int i = 0; i < actor_cnt - 1; i++) {
        for (int j = i + 1; j < actor_cnt; j++) {
            if (actors[j].y < actors[i].y) {
                SplashActor tmp = actors[i];
                actors[i] = actors[j];
                actors[j] = tmp;
            }
        }
    }

    for (int i = 0; i < actor_cnt; i++) {
        SplashActor a = actors[i];
        int spr_w = 16 * a.scale;
        int spr_h = 16 * a.scale;
        int draw_x = a.x - spr_w / 2;
        int draw_y = a.y - spr_h + 2 * a.scale - a.hop_y;
        draw_sprite_scaled(hdc, draw_x, draw_y, a.scale, a.piece);
    }

    if (burst_cnt > 0) {
        HBRUSH brSpark1 = CreateSolidBrush(COL_SEL);
        HBRUSH brSpark2 = CreateSolidBrush(RGB(255, 255, 255));
        for (int b = 0; b < burst_cnt; b++) {
            int r = (bursts[b].alpha + 1) * 4;
            for (int s = 0; s < 8; s++) {
                int dx = (s % 3 - 1) * r;
                int dy = (s / 3 - 1) * r;
                RECT sp = {bursts[b].cx + dx - 3, bursts[b].cy + dy - 3, bursts[b].cx + dx + 3, bursts[b].cy + dy + 3};
                FillRect(hdc, &sp, (s % 2 == 0) ? brSpark1 : brSpark2);
            }
        }
        DeleteObject(brSpark1);
        DeleteObject(brSpark2);
    }

    // 4. Крупный логотип SYNCHESS в небе и пульсирующая надпись старта
    draw_pixel_logo_word(hdc, cx - 222, 68, 8, splash_ticks);

    if ((splash_ticks / 18) % 2 == 0) {
        RECT press_rc = {0, 276, W, 304};
        draw_pixel_text_centered(hdc, press_rc, 2, COL_SEL, 1, "PRESS ANY KEY OR CLICK TO START");
    }

}

int menu_hover_btn = -1;

void draw_fancy_menu_btn(HDC hdc, RECT rc, const char* text, COLORREF bg_col, COLORREF hi_col, COLORREF sh_col, COLORREF border_col, int hovered) {
    int dy = hovered ? -2 : 0;
    RECT r = {rc.left, rc.top + dy, rc.right, rc.bottom + dy};

    RECT rShadow = {r.left + 3, r.top + 4, r.right + 3, r.bottom + 4};
    HBRUSH brShad = CreateSolidBrush(RGB(10, 12, 18));
    FillRect(hdc, &rShadow, brShad);
    DeleteObject(brShad);

    HBRUSH brBg = CreateSolidBrush(bg_col);
    FillRect(hdc, &r, brBg);
    DeleteObject(brBg);

    HBRUSH brHi = CreateSolidBrush(hi_col);
    HBRUSH brLo = CreateSolidBrush(sh_col);
    RECT rTop = {r.left + 2, r.top + 2, r.right - 2, r.top + 5};
    RECT rBot = {r.left + 2, r.bottom - 5, r.right - 2, r.bottom - 2};
    FillRect(hdc, &rTop, brHi);
    FillRect(hdc, &rBot, brLo);
    DeleteObject(brHi);
    DeleteObject(brLo);

    HPEN pen = CreatePen(PS_SOLID, 2, hovered ? COL_SEL : border_col);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    DeleteObject(pen);

    draw_pixel_text_centered(hdc, r, 3, hovered ? COL_SEL : RGB(248, 250, 255), 1, text);
}

void draw_retro_backdrop(HDC hdc, int W_in, int H_in, int star_max_y) {
    int W = 800;
    int H = 665;
    RECT rc = {0, 0, W, H};
    HBRUSH bg = CreateSolidBrush(COL_BG);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);

    // Чистое живое звёздное поле без каких-либо рамок и краевых полос
    for (int i = 0; i < 52; i++) {
        unsigned int h1 = (unsigned int)(i * 2654435761u);
        unsigned int h2 = (unsigned int)((i + 23) * 1597334677u);
        int sx = (int)((h1 % (unsigned int)(W - 40) + (unsigned int)(splash_ticks / 3)) % (unsigned int)(W - 40)) + 20;
        int sy = (int)(h2 % (unsigned int)star_max_y) + 14;
        int tw = (splash_ticks / 9 + i * 3) % 10;
        if (tw < 4) continue;
        HBRUSH hSt = CreateSolidBrush(tw > 7 ? RGB(95, 118, 166) : RGB(44, 54, 80));
        RECT rSt = {sx, sy, sx + 2, sy + 2};
        FillRect(hdc, &rSt, hSt);
        DeleteObject(hSt);
    }
}

void draw_side_banner(HDC hdc, int x, int y, COLORREF main_col, COLORREF hi_col, COLORREF sh_col) {
    // Компактный пиксельный штандарт (знамя) с древком и наконечником
    HBRUSH brPole = CreateSolidBrush(RGB(115, 130, 165));
    HBRUSH brTip  = CreateSolidBrush(COL_SEL);
    HBRUSH brMain = CreateSolidBrush(main_col);
    HBRUSH brHi   = CreateSolidBrush(hi_col);
    HBRUSH brSh   = CreateSolidBrush(sh_col);

    // Наконечник и древко
    RECT tip = {x + 17, y - 8, x + 23, y - 2};
    RECT bar = {x + 2, y, x + 38, y + 4};
    FillRect(hdc, &tip, brTip);
    FillRect(hdc, &bar, brPole);

    // Полотнище знамения (ступенчатый вымпел)
    RECT body1 = {x + 6, y + 4, x + 34, y + 36};
    RECT body2 = {x + 10, y + 36, x + 30, y + 44};
    RECT body3 = {x + 15, y + 44, x + 25, y + 50};
    FillRect(hdc, &body1, brMain);
    FillRect(hdc, &body2, brMain);
    FillRect(hdc, &body3, brSh);

    // Вертикальная полоса-блик и пиксельный ромб в центре
    RECT stripe = {x + 8, y + 6, x + 11, y + 34};
    RECT gem = {x + 17, y + 17, x + 23, y + 23};
    FillRect(hdc, &stripe, brHi);
    FillRect(hdc, &gem, brTip);

    DeleteObject(brPole); DeleteObject(brTip);
    DeleteObject(brMain); DeleteObject(brHi); DeleteObject(brSh);
}

void draw_menu(HDC hdc) {
    HWND hwnd = WindowFromDC(hdc);
    RECT cli = {0, 0, 784, 626};
    if (hwnd) GetClientRect(hwnd, &cli);
    int W = (cli.right > 100) ? cli.right : 784;
    int H = (cli.bottom > 100) ? cli.bottom : 626;
    int cx = W / 2;

    draw_retro_backdrop(hdc, W, H, 390);

    const ColorTheme *ct = &COLOR_THEMES[opt_color_theme];

    // 1. Логотип SYNCHESS без рамки, выровненный строго по геометрическому центру (ширина 444 px -> cx - 222)
    draw_pixel_logo_word(hdc, cx - 222, 42, 8, splash_ticks);

    // 2. Двухцветный разделитель и подзаголовок строго по центру
    HBRUSH brBlue = CreateSolidBrush(ct->p_main);
    HBRUSH brRed  = CreateSolidBrush(ct->e_main);
    RECT l1 = {cx - 240, 134, cx - 4, 137};
    RECT l2 = {cx + 4, 134, cx + 240, 137};
    FillRect(hdc, &l1, brBlue);
    FillRect(hdc, &l2, brRed);
    DeleteObject(brBlue);
    DeleteObject(brRed);

    RECT sub_rc = {0, 146, W, 168};
    draw_pixel_text_centered(hdc, sub_rc, 2, RGB(170, 190, 230), 1, "SIMULTANEOUS TACTICAL CHESS");

    // 3. Декоративные штандарты армий слева и справа от кнопок (уравновешивают экран без рамок)
    draw_side_banner(hdc, cx - 285, 280, ct->p_main, ct->p_hi, ct->p_sh);
    draw_side_banner(hdc, cx + 245, 280, ct->e_main, ct->e_hi, ct->e_sh);

    // 4. Объёмные кнопки меню строго по центру
    int bw = 310;
    RECT btn_start = {cx - bw / 2, 222, cx + bw / 2, 274};
    RECT btn_opt   = {cx - bw / 2, 288, cx + bw / 2, 340};
    RECT btn_exit  = {cx - bw / 2, 354, cx + bw / 2, 406};

    draw_fancy_menu_btn(hdc, btn_start, "START GAME",
        RGB(42, 102, 168), RGB(75, 148, 225), RGB(26, 64, 112), COL_PLAYER_HI,
        menu_hover_btn == 0);

    draw_fancy_menu_btn(hdc, btn_opt, "OPTIONS",
        RGB(48, 58, 86), RGB(76, 90, 128), RGB(30, 36, 56), RGB(135, 150, 185),
        menu_hover_btn == 1);

    draw_fancy_menu_btn(hdc, btn_exit, "EXIT",
        RGB(132, 38, 52), RGB(182, 62, 80), RGB(84, 22, 32), COL_ENEMY_HI,
        menu_hover_btn == 2);

    // 5. Пешки-курсоры на пиксельных пьедесталах у активной кнопки
    static int sticky_menu_idx = 0;
    if (menu_hover_btn >= 0 && menu_hover_btn <= 2) sticky_menu_idx = menu_hover_btn;
    int bob = ((splash_ticks / 12) % 2) * 2;
    int base_py = 232 + sticky_menu_idx * 66;
    int py_pawn = base_py - bob;

    HBRUSH brPad = CreateSolidBrush(RGB(36, 44, 68));
    RECT padL = {cx - bw / 2 - 40, base_py + 27, cx - bw / 2 - 12, base_py + 31};
    RECT padR = {cx + bw / 2 + 12, base_py + 27, cx + bw / 2 + 40, base_py + 31};
    FillRect(hdc, &padL, brPad);
    FillRect(hdc, &padR, brPad);
    DeleteObject(brPad);

    draw_sprite_scaled(hdc, cx - bw / 2 - 42, py_pawn, 2, 1);
    draw_sprite_scaled(hdc, cx + bw / 2 + 10, py_pawn, 2, -1);

    // 6. Широкая трёхрядная шахматная арена (8x3) с перспективой внизу экрана
    const BoardTheme *bt = &BOARD_THEMES[opt_board_theme];
    int board_w = 8 * 60;
    int board_x = cx - board_w / 2;
    int floor_top = 474;

    HBRUSH sL1 = CreateSolidBrush(bt->light);
    HBRUSH sD1 = CreateSolidBrush(bt->dark);
    HBRUSH sL2 = CreateSolidBrush(RGB((GetRValue(bt->light) * 4) / 5, (GetGValue(bt->light) * 4) / 5, (GetBValue(bt->light) * 4) / 5));
    HBRUSH sD2 = CreateSolidBrush(RGB((GetRValue(bt->dark) * 4) / 5,  (GetGValue(bt->dark) * 4) / 5,  (GetBValue(bt->dark) * 4) / 5));
    HBRUSH sL3 = CreateSolidBrush(RGB((GetRValue(bt->light) * 3) / 5, (GetGValue(bt->light) * 3) / 5, (GetBValue(bt->light) * 3) / 5));
    HBRUSH sD3 = CreateSolidBrush(RGB((GetRValue(bt->dark) * 3) / 5,  (GetGValue(bt->dark) * 3) / 5,  (GetBValue(bt->dark) * 3) / 5));
    HBRUSH sFootSh = CreateSolidBrush(RGB(22, 26, 40));

    for (int col = 0; col < 8; col++) {
        int cell_x = board_x + col * 60;
        RECT r1 = {cell_x, floor_top, cell_x + 60, floor_top + 12};
        FillRect(hdc, &r1, (col % 2 == 0) ? sL1 : sD1);

        RECT r2 = {cell_x, floor_top + 12, cell_x + 60, floor_top + 23};
        FillRect(hdc, &r2, (col % 2 == 1) ? sL2 : sD2);

        RECT r3 = {cell_x, floor_top + 23, cell_x + 60, floor_top + 33};
        FillRect(hdc, &r3, (col % 2 == 0) ? sL3 : sD3);

        RECT fsh = {cell_x + 14, floor_top + 3, cell_x + 46, floor_top + 8};
        FillRect(hdc, &fsh, sFootSh);
    }
    DeleteObject(sL1); DeleteObject(sD1);
    DeleteObject(sL2); DeleteObject(sD2);
    DeleteObject(sL3); DeleteObject(sD3);
    DeleteObject(sFootSh);

    int blue_squad[4] = {4, 2, 3, 6};
    int red_squad[4]  = {-5, -3, -2, -4};
    for (int i = 0; i < 4; i++) {
        draw_sprite_scaled(hdc, board_x + 6 + i * 60, floor_top - 41, 3, blue_squad[i]);
        draw_sprite_scaled(hdc, board_x + 6 + (i + 4) * 60, floor_top - 41, 3, red_squad[i]);
    }

    // 7. Кликабельный бейдж быстрого переключения AI и SET + подпись автора
    RECT badge_rc = {cx - 310, 526, cx + 310, 554};
    HBRUSH brBdg = CreateSolidBrush(RGB(22, 28, 45));
    FillRect(hdc, &badge_rc, brBdg);
    DeleteObject(brBdg);
    HPEN penBdg = CreatePen(PS_SOLID, 1, RGB(48, 62, 92));
    SelectObject(hdc, penBdg);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, badge_rc.left, badge_rc.top, badge_rc.right, badge_rc.bottom);
    DeleteObject(penBdg);

    char cfg_line[128];
    sprintf(cfg_line, "AI: %s  |  SET: %s  |  BGM: %s",
            opt_ai_hard ? "TACTICAL" : "CASUAL",
            style_names[opt_piece_style],
            opt_music ? "ON" : "OFF");
    draw_pixel_text_centered(hdc, badge_rc, 2, RGB(155, 180, 225), 1, cfg_line);

    RECT foot_rc = {0, 576, W, 608};
    draw_pixel_text_centered(hdc, foot_rc, 2, RGB(180, 200, 235), 1, "SYNCHESS BY PAPPER 2026");
}

void draw_options(HDC hdc) {
    HWND hwnd = WindowFromDC(hdc);
    RECT cli = {0, 0, 784, 626};
    if (hwnd) GetClientRect(hwnd, &cli);
    int W = (cli.right > 100) ? cli.right : 784;
    int H = (cli.bottom > 100) ? cli.bottom : 626;
    draw_retro_backdrop(hdc, W, H, 95);

    SetBkMode(hdc, TRANSPARENT);

    HFONT fTitle = CreateFont(34, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Consolas");
    SelectObject(hdc, fTitle);
    SetTextColor(hdc, COL_SEL);
    RECT title_rc = {0, 18, 800, 58};
    draw_pixel_text_centered(hdc, title_rc, 4, COL_SEL, 1, "OPTIONS");
    DeleteObject(fTitle);

    HFONT fBtn = CreateFont(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Consolas");
    SelectObject(hdc, fBtn);

    char txt_snd[64], txt_trc[64], txt_ai[64], txt_sty[64], txt_col[64], txt_brd[64];
    sprintf(txt_snd, "SOUND FX (8-BIT): %s", opt_sound ? "ON" : "OFF");
    sprintf(txt_trc, "LAST MOVE FRAMES: %s", opt_show_traces ? "ON" : "OFF");
    sprintf(txt_ai,  "AI DIFFICULTY: %s", opt_ai_hard ? "TACTICAL" : "CASUAL");
    sprintf(txt_sty, "PIECE DESIGN: %s", style_names[opt_piece_style]);
    sprintf(txt_col, "SIDE COLORS: %s", COLOR_THEMES[opt_color_theme].name);
    sprintf(txt_brd, "BOARD THEME: %s", BOARD_THEMES[opt_board_theme].name);

    RECT b1 = {185, 70,  615, 108};
    RECT b2 = {185, 118, 615, 156};
    RECT b3 = {185, 166, 615, 204};
    RECT b4 = {185, 214, 615, 252};
    RECT b5 = {185, 262, 615, 300};
    RECT b6 = {185, 310, 615, 348};
    RECT b7 = {260, 496, 540, 540};

    draw_retro_button(hdc, b1, txt_snd, RGB(52, 62, 88), COL_PLAYER_HI);
    draw_retro_button(hdc, b2, txt_trc, RGB(52, 62, 88), COL_PLAYER_HI);
    draw_retro_button(hdc, b3, txt_ai,  RGB(52, 62, 88), COL_PLAYER_HI);
    draw_retro_button(hdc, b4, txt_sty, RGB(58, 72, 105), COL_SEL);
    draw_retro_button(hdc, b5, txt_col, RGB(58, 72, 105), COL_SEL);
    draw_retro_button(hdc, b6, txt_brd, RGB(58, 72, 105), COL_SEL);

    int prev_x = 185, prev_y = 364;
    int cell_w = 53, cell_h = 114;
    const BoardTheme *bt = &BOARD_THEMES[opt_board_theme];
    HBRUSH brL = CreateSolidBrush(bt->light);
    HBRUSH brD = CreateSolidBrush(bt->dark);
    for (int i = 0; i < 8; i++) {
        RECT cell = {prev_x + i * cell_w, prev_y, prev_x + (i + 1) * cell_w, prev_y + cell_h};
        FillRect(hdc, &cell, (i % 2 == 0) ? brL : brD);
    }
    DeleteObject(brL);
    DeleteObject(brD);

    HPEN pPrev = CreatePen(PS_SOLID, 2, RGB(140, 155, 190));
    SelectObject(hdc, pPrev);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, prev_x, prev_y, prev_x + 8 * cell_w, prev_y + cell_h);
    DeleteObject(pPrev);

    int preview_pieces[8] = {1, 2, 4, 6, -6, -4, -2, -1};
    for (int i = 0; i < 8; i++) {
        draw_sprite_scaled(hdc, prev_x + 2 + i * cell_w, prev_y + 33, 3, preview_pieces[i]);
    }

    draw_retro_button(hdc, b7, "< BACK TO MENU", RGB(45, 115, 185), RGB(220, 235, 255));
    DeleteObject(fBtn);

    HFONT fFoot = CreateFont(17, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Consolas");
    SelectObject(hdc, fFoot);
    SetTextColor(hdc, RGB(165, 185, 220));
    RECT foot_rc = {0, 558, 800, 590};
    draw_pixel_text_centered(hdc, foot_rc, 2, RGB(175, 195, 230), 1, "SYNCHESS BY PAPPER 2026");
    DeleteObject(fFoot);
    RECT mus_cred_rc = {0, 594, 800, 620};
    draw_pixel_text_centered(hdc, mus_cred_rc, 2, RGB(145, 168, 215), 1, "MUSIC BY K.RAMP");
}

void draw_pixel_music_button(HDC hdc, int bx, int by, int bw, int bh, int is_on) {
    RECT r = {bx, by, bx + bw, by + bh};
    HBRUSH brBg = CreateSolidBrush(is_on ? RGB(34, 72, 118) : RGB(46, 34, 48));
    FillRect(hdc, &r, brBg);
    DeleteObject(brBg);

    HPEN pen = CreatePen(PS_SOLID, 2, is_on ? COL_PLAYER_HI : RGB(150, 100, 120));
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    DeleteObject(pen);

    // Пиксельный спрайт двойной восьмой ноты (12x12)
    static const char* NOTE_SPR[12] = {
        "....OOOOOO..",
        "....OXXXXO..",
        "....OXXXXO..",
        "....O..O.O..",
        "....O..O.O..",
        "....O..O.O..",
        ".OOOO..O.O..",
        "OXXXXOOOOO..",
        "OXXXXOXXXXO.",
        ".OOOOOXXXXO.",
        "......OOOO..",
        "............"
    };

    int scale = 2;
    int ox = bx + (bw - 12 * scale) / 2;
    int oy = by + (bh - 12 * scale) / 2;

    HBRUSH brOut = CreateSolidBrush(RGB(14, 18, 28));
    HBRUSH brNote = CreateSolidBrush(is_on ? COL_SEL : RGB(145, 130, 145));

    for (int row = 0; row < 12; row++) {
        for (int col = 0; col < 12; col++) {
            char ch = NOTE_SPR[row][col];
            if (ch == '.') continue;
            RECT px = {ox + col * scale, oy + row * scale, ox + (col + 1) * scale, oy + (row + 1) * scale};
            FillRect(hdc, &px, (ch == 'O') ? brOut : brNote);
        }
    }
    DeleteObject(brOut);
    DeleteObject(brNote);

    // Красная диагональная черта, если музыка выключена
    if (!is_on) {
        HPEN slashPen = CreatePen(PS_SOLID, 3, RGB(235, 70, 90));
        SelectObject(hdc, slashPen);
        MoveToEx(hdc, bx + 6, by + bh - 6, NULL);
        LineTo(hdc, bx + bw - 6, by + 6);
        DeleteObject(slashPen);
    }
}

void draw_side_panel(HDC hdc) {
    int panel_x = OFFSET_X + BOARD_SIZE * CELL_SIZE + 20;
    int panel_y = OFFSET_Y;
    int panel_w = 210;
    int panel_h = BOARD_SIZE * CELL_SIZE;

    RECT p_rc = {panel_x, panel_y, panel_x + panel_w, panel_y + panel_h};
    HBRUSH p_bg = CreateSolidBrush(COL_PANEL);
    FillRect(hdc, &p_rc, p_bg);
    DeleteObject(p_bg);

    HPEN border = CreatePen(PS_SOLID, 2, RGB(55, 65, 90));
    SelectObject(hdc, border);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, panel_x, panel_y, panel_x + panel_w, panel_y + panel_h);
    DeleteObject(border);

    RECT menu_rc = {panel_x + 12, panel_y + 8, panel_x + panel_w - 12, panel_y + 32};
    draw_retro_button(hdc, menu_rc, "MAIN MENU [ESC]", RGB(55, 65, 92), RGB(140, 155, 190));

    RECT undo_rc = {panel_x + 12, panel_y + 38, panel_x + panel_w - 12, panel_y + 62};
    draw_retro_button(hdc, undo_rc, "< UNDO [Z]", hist_len > 0 ? RGB(60, 85, 130) : RGB(40, 45, 60), RGB(120, 140, 175));

    char hdr_red[32], hdr_blue[32];
    sprintf(hdr_red,  "CAPTURED RED (%d)", dead_red_cnt);
    sprintf(hdr_blue, "LOST BLUE (%d)", dead_blue_cnt);

    // Компактная сетка сбитых фигур (8 в ряд, масштаб 1, шаг 23x28), чтобы не залезать на блок нотации
    draw_pixel_text(hdc, panel_x + 12, panel_y + 70, 2, COL_ENEMY_HI, 1, hdr_red);
    for (int i = 0; i < dead_red_cnt && i < 16; i++) {
        int col = i % 8;
        int row = i / 8;
        draw_sprite_scaled(hdc, panel_x + 12 + col * 23, panel_y + 88 + row * 28, 1, -dead_red[i]);
    }

    int mid_y = panel_y + 150;
    draw_pixel_text(hdc, panel_x + 12, mid_y, 2, COL_PLAYER_HI, 1, hdr_blue);
    for (int i = 0; i < dead_blue_cnt && i < 16; i++) {
        int col = i % 8;
        int row = i / 8;
        draw_sprite_scaled(hdc, panel_x + 12 + col * 23, mid_y + 18 + row * 28, 1, dead_blue[i]);
    }

    // Блок интерактивной нотации строго ниже сбитых фигур (log_y = panel_y + 232)
    int log_y = panel_y + 232;
    int log_h = panel_h - 240 - (game_over ? 34 : 0);
    RECT log_box = {panel_x + 10, log_y, panel_x + panel_w - 10, log_y + log_h};
    HBRUSH l_bg = CreateSolidBrush(RGB(16, 20, 32));
    FillRect(hdc, &log_box, l_bg);
    DeleteObject(l_bg);

    HPEN l_pen = CreatePen(PS_SOLID, 1, game_over ? COL_SEL : RGB(75, 90, 125));
    SelectObject(hdc, l_pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, log_box.left, log_box.top, log_box.right, log_box.bottom);
    DeleteObject(l_pen);

    draw_pixel_text(hdc, panel_x + 16, log_y + 6, 2, COL_SEL, 1, "NOTATION:");

    RECT btn_up = {panel_x + panel_w - 50, log_y + 4, panel_x + panel_w - 32, log_y + 20};
    RECT btn_dn = {panel_x + panel_w - 30, log_y + 4, panel_x + panel_w - 12, log_y + 20};
    draw_retro_button(hdc, btn_up, "^", RGB(52, 64, 92), RGB(130, 145, 180));
    draw_retro_button(hdc, btn_dn, "v", RGB(52, 64, 92), RGB(130, 145, 180));

    int visible_rows = (log_h - 26) / 21;
    if (visible_rows < 1) visible_rows = 1;

    int max_scroll = (notation_cnt > visible_rows) ? (notation_cnt - visible_rows) : 0;
    if (notation_scroll > max_scroll) notation_scroll = max_scroll;
    if (notation_scroll < 0) notation_scroll = 0;

    if (notation_cnt == 0) {
        draw_pixel_text(hdc, panel_x + 16, log_y + 30, 2, RGB(120, 135, 165), 0, "NO MOVES YET");
    } else {
        for (int r = 0; r < visible_rows; r++) {
            int idx = notation_scroll + r;
            if (idx >= notation_cnt) break;

            int ry = log_y + 25 + r * 21;
            RECT row_rc = {panel_x + 14, ry, panel_x + panel_w - 14, ry + 19};
            HBRUSH r_bg = CreateSolidBrush((idx % 2 == 0) ? RGB(24, 30, 46) : RGB(30, 37, 56));
            FillRect(hdc, &row_rc, r_bg);
            DeleteObject(r_bg);

            char short_row[20];
            strncpy(short_row, notation_log[idx], 15);
            short_row[15] = '\0';
            draw_pixel_text(hdc, panel_x + 16, ry + 3, 2, RGB(225, 235, 250), 0, short_row);
        }
    }

    if (game_over && notation_cnt > 0) {
        RECT copy_rc = {panel_x + 10, panel_y + panel_h - 30, panel_x + panel_w - 10, panel_y + panel_h - 6};
        draw_retro_button(hdc, copy_rc, "COPY NOTATION", RGB(48, 125, 85), RGB(150, 240, 185));
    }
}

void draw_promotion_modal(HDC hdc) {
    if (!promo_active) return;

    int bx = OFFSET_X + 70;
    int by = OFFSET_Y + 185;
    int bw = 370;
    int bh = 135;

    RECT box = {bx, by, bx + bw, by + bh};
    HBRUSH bg = CreateSolidBrush(RGB(22, 28, 44));
    FillRect(hdc, &box, bg);
    DeleteObject(bg);

    HPEN pen = CreatePen(PS_SOLID, 3, COL_SEL);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, bx, by, bx + bw, by + bh);
    DeleteObject(pen);

    SetTextColor(hdc, COL_SEL);
    RECT title_rc = {bx, by + 10, bx + bw, by + 34};
    draw_pixel_text_centered(hdc, title_rc, 2, COL_SEL, 1, "CHOOSE PROMOTION PIECE");

    int choices[4] = {5, 4, 3, 2};
    for (int i = 0; i < 4; i++) {
        int cx = bx + 25 + i * 85;
        int cy = by + 45;
        RECT slot = {cx, cy, cx + 68, cy + 68};
        HBRUSH sbg = CreateSolidBrush(COL_LIGHT);
        FillRect(hdc, &slot, sbg);
        DeleteObject(sbg);

        draw_pixel_piece(hdc, cx + 2, cy + 2, choices[i]);
    }
}

void net_cleanup() {
    if (net_peer_sock != INVALID_SOCKET) { closesocket(net_peer_sock); net_peer_sock = INVALID_SOCKET; }
    if (net_listen_sock != INVALID_SOCKET) { closesocket(net_listen_sock); net_listen_sock = INVALID_SOCKET; }
    net_connected = 0;
    my_move_ready = 0;
    opp_move_ready = 0;
}

void net_detect_local_ip() {
    char host[128];
    if (gethostname(host, sizeof(host)) == 0) {
        struct hostent *he = gethostbyname(host);
        if (he && he->h_addr_list[0]) {
            struct in_addr addr;
            memcpy(&addr, he->h_addr_list[0], sizeof(struct in_addr));
            strcpy(net_local_ip, inet_ntoa(addr));
        }
    }
}

void net_start_host() {
    net_cleanup();
    net_detect_local_ip();
    net_is_host = 1;
    net_listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (net_listen_sock == INVALID_SOCKET) {
        strcpy(net_status_msg, "SOCKET ERROR");
        return;
    }
    u_long mode = 1;
    ioctlsocket(net_listen_sock, FIONBIO, &mode);

    struct sockaddr_in srv = {0};
    srv.sin_family = AF_INET;
    srv.sin_addr.s_addr = INADDR_ANY;
    srv.sin_port = htons(27015);

    if (bind(net_listen_sock, (struct sockaddr*)&srv, sizeof(srv)) == SOCKET_ERROR ||
        listen(net_listen_sock, 1) == SOCKET_ERROR) {
        strcpy(net_status_msg, "PORT 27015 BUSY");
        net_cleanup();
        return;
    }
    sprintf(net_status_msg, "HOSTING ON %s:27015 - WAITING...", net_local_ip);
}

void init_game(void);

void net_connect_to_host() {
    net_cleanup();
    net_is_host = 0;
    net_peer_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (net_peer_sock == INVALID_SOCKET) {
        strcpy(net_status_msg, "SOCKET ERROR");
        return;
    }
    struct sockaddr_in srv = {0};
    srv.sin_family = AF_INET;
    srv.sin_port = htons(27015);
    srv.sin_addr.s_addr = inet_addr(net_ip_input);

    if (connect(net_peer_sock, (struct sockaddr*)&srv, sizeof(srv)) == SOCKET_ERROR) {
        strcpy(net_status_msg, "CONNECTION FAILED! CHECK IP/HOST");
        net_cleanup();
        return;
    }
    u_long mode = 1;
    ioctlsocket(net_peer_sock, FIONBIO, &mode);
    net_connected = 1;
    game_mode = MODE_NET;
    init_game();
    sprintf(status_text, "CONNECTED (RED)! SELECT RED PIECE");
    current_screen = SCREEN_GAME;
}

void net_send_move(int x1, int y1, int x2, int y2) {
    if (!net_connected || net_peer_sock == INVALID_SOCKET) return;
    char pkt[32];
    sprintf(pkt, "M:%d,%d,%d,%d\n", x1, y1, x2, y2);
    send(net_peer_sock, pkt, (int)strlen(pkt), 0);
}

void resolve_turn_explicit(int px1, int py1, int px2, int py2, int ax1, int ay1, int ax2, int ay2);

void net_poll(HWND hwnd) {
    if (net_listen_sock != INVALID_SOCKET && !net_connected) {
        SOCKET client = accept(net_listen_sock, NULL, NULL);
        if (client != INVALID_SOCKET) {
            net_peer_sock = client;
            u_long mode = 1;
            ioctlsocket(net_peer_sock, FIONBIO, &mode);
            closesocket(net_listen_sock);
            net_listen_sock = INVALID_SOCKET;
            net_connected = 1;
            game_mode = MODE_NET;
            init_game();
            sprintf(status_text, "OPPONENT JOINED! YOU ARE BLUE");
            current_screen = SCREEN_GAME;
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }

    if (net_connected && net_peer_sock != INVALID_SOCKET) {
        char buf[128];
        int n = recv(net_peer_sock, buf, sizeof(buf) - 1, 0);
        if (n > 0) {
            buf[n] = '\0';
            int rx1, ry1, rx2, ry2;
            if (sscanf(buf, "M:%d,%d,%d,%d", &rx1, &ry1, &rx2, &ry2) == 4) {
                opp_mx1 = rx1; opp_my1 = ry1; opp_mx2 = rx2; opp_my2 = ry2;
                opp_move_ready = 1;
                if (my_move_ready && opp_move_ready) {
                    my_move_ready = 0;
                    opp_move_ready = 0;
                    if (net_is_host) {
                        resolve_turn_explicit(my_mx1, my_my1, my_mx2, my_my2, opp_mx1, opp_my1, opp_mx2, opp_my2);
                    } else {
                        resolve_turn_explicit(opp_mx1, opp_my1, opp_mx2, opp_my2, my_mx1, my_my1, my_mx2, my_my2);
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    sprintf(status_text, "OPPONENT LOCKED MOVE! YOUR TURN...");
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
        } else if (n == 0) {
            net_cleanup();
            sprintf(status_text, "OPPONENT DISCONNECTED!");
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }
}


void draw_mode_select(HDC hdc) {
    HWND hwnd = WindowFromDC(hdc);
    RECT cli = {0, 0, 784, 626};
    if (hwnd) GetClientRect(hwnd, &cli);
    int W = (cli.right > 100) ? cli.right : 784;
    int H = (cli.bottom > 100) ? cli.bottom : 626;
    int cx = W / 2;

    draw_retro_backdrop(hdc, W, H, 120);

    RECT t_rc = {0, 46, W, 92};
    draw_pixel_text_centered(hdc, t_rc, 4, COL_SEL, 1, "SELECT GAME MODE");

    RECT b1 = {cx - 220, 145, cx + 220, 205};
    RECT b2 = {cx - 220, 230, cx + 220, 290};
    RECT b3 = {cx - 220, 315, cx + 220, 375};
    RECT b4 = {cx - 150, 445, cx + 150, 495};

    draw_fancy_menu_btn(hdc, b1, "1P VS AI", RGB(42, 102, 168), RGB(75, 148, 225), RGB(26, 64, 112), COL_PLAYER_HI, 0);
    draw_fancy_menu_btn(hdc, b2, "2P HOT-SEAT (LOCAL)", RGB(44, 118, 82), RGB(78, 178, 128), RGB(26, 74, 50), RGB(145, 235, 180), 0);
    draw_fancy_menu_btn(hdc, b3, "2P NETWORK (DIRECT IP)", RGB(142, 42, 62), RGB(192, 68, 92), RGB(92, 24, 38), COL_ENEMY_HI, 0);
    draw_fancy_menu_btn(hdc, b4, "< BACK TO MENU", RGB(48, 58, 86), RGB(76, 90, 128), RGB(30, 36, 56), RGB(165, 185, 220), 0);

    RECT foot_rc = {0, 548, W, 580};
    draw_pixel_text_centered(hdc, foot_rc, 2, RGB(180, 200, 235), 1, "SYNCHESS BY PAPPER 2026");
}

void draw_net_lobby(HDC hdc) {
    HWND hwnd = WindowFromDC(hdc);
    RECT cli = {0, 0, 784, 626};
    if (hwnd) GetClientRect(hwnd, &cli);
    int W = (cli.right > 100) ? cli.right : 784;
    int H = (cli.bottom > 100) ? cli.bottom : 626;
    int cx = W / 2;

    draw_retro_backdrop(hdc, W, H, 110);

    RECT t_rc = {0, 38, W, 84};
    draw_pixel_text_centered(hdc, t_rc, 4, COL_SEL, 1, "NETWORK BATTLE (IP)");

    char ip_info[96];
    sprintf(ip_info, "YOUR LOCAL IP: %s", net_local_ip);
    RECT l_rc = {0, 98, W, 124};
    draw_pixel_text_centered(hdc, l_rc, 2, COL_PLAYER_HI, 1, ip_info);

    RECT b_host = {cx - 190, 146, cx + 190, 200};
    draw_fancy_menu_btn(hdc, b_host, "HOST GAME (PLAY BLUE)", RGB(42, 102, 168), RGB(75, 148, 225), RGB(26, 64, 112), COL_PLAYER_HI, 0);

    RECT lbl_ip = {cx - 190, 226, cx + 190, 250};
    draw_pixel_text_centered(hdc, lbl_ip, 2, RGB(210, 220, 240), 1, "OPPONENT IP ADDRESS (TYPE):");

    RECT ip_box = {cx - 190, 256, cx + 190, 302};
    HBRUSH ib = CreateSolidBrush(RGB(16, 20, 32));
    FillRect(hdc, &ip_box, ib);
    DeleteObject(ib);
    HPEN ip_pen = CreatePen(PS_SOLID, 2, COL_SEL);
    SelectObject(hdc, ip_pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, ip_box.left, ip_box.top, ip_box.right, ip_box.bottom);
    DeleteObject(ip_pen);

    char ip_disp[40];
    sprintf(ip_disp, "%s_", net_ip_input);
    draw_pixel_text_centered(hdc, ip_box, 3, RGB(255, 255, 255), 1, ip_disp);

    RECT b_join = {cx - 190, 322, cx + 190, 376};
    draw_fancy_menu_btn(hdc, b_join, "JOIN BY IP (PLAY RED)", RGB(142, 42, 62), RGB(192, 68, 92), RGB(92, 24, 38), COL_ENEMY_HI, 0);

    RECT st_rc = {40, 402, W - 40, 434};
    draw_pixel_text_centered(hdc, st_rc, 2, COL_SEL, 1, net_status_msg);

    RECT b_back = {cx - 140, 468, cx + 140, 516};
    draw_fancy_menu_btn(hdc, b_back, "< BACK", RGB(48, 58, 86), RGB(76, 90, 128), RGB(30, 36, 56), RGB(165, 185, 220), 0);
}

void draw_game(HDC hdc) {
    if (current_screen == SCREEN_SPLASH) {
        draw_splash(hdc);
        return;
    }
    if (current_screen == SCREEN_MENU) {
        draw_menu(hdc);
        return;
    }
    if (current_screen == SCREEN_OPTIONS) {
        draw_options(hdc);
        return;
    }

    RECT rc = {0, 0, 800, 665};
    HBRUSH bg = CreateSolidBrush(COL_BG);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COL_TEXT);

    HFONT hFontTitle = CreateFont(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Consolas");
    SelectObject(hdc, hFontTitle);
    draw_pixel_text(hdc, OFFSET_X, 14, 3, COL_SEL, 1, "SYNCHESS");
    draw_pixel_text(hdc, OFFSET_X, 44, 2, COL_TEXT, 1, status_text);
    DeleteObject(hFontTitle);

    HFONT hFontSmall = CreateFont(13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Consolas");
    SelectObject(hdc, hFontSmall);

    int blue_in_check = is_king_in_check(board, 1);
    int red_in_check  = is_king_in_check(board, -1);

    for (int y = 0; y < BOARD_SIZE; y++) {
        for (int x = 0; x < BOARD_SIZE; x++) {
            int px = OFFSET_X + x * CELL_SIZE;
            int py = OFFSET_Y + y * CELL_SIZE;
            RECT cell = {px, py, px + CELL_SIZE, py + CELL_SIZE};

            COLORREF c = ((x + y) % 2 == 0) ? BOARD_THEMES[opt_board_theme].light : BOARD_THEMES[opt_board_theme].dark;
            if (x == sel_x && y == sel_y) c = COL_SEL;
            else if (sel_x != -1 && valid_moves[y][x]) c = COL_VALID;

            if ((board[y][x] == 6 && blue_in_check) || (board[y][x] == -6 && red_in_check)) {
                c = COL_CHECK;
            }

            HBRUSH cb = CreateSolidBrush(c);
            FillRect(hdc, &cell, cb);
            DeleteObject(cb);

            if (opt_show_traces) {
                if ((x == last_px1 && y == last_py1) || (x == last_px2 && y == last_py2)) {
                    HPEN penP = CreatePen(PS_SOLID, 2, COL_PLAYER);
                    SelectObject(hdc, penP);
                    SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, px + 2, py + 2, px + CELL_SIZE - 2, py + CELL_SIZE - 2);
                    DeleteObject(penP);
                }
                if ((x == last_ax1 && y == last_ay1) || (x == last_ax2 && y == last_ay2)) {
                    HPEN penA = CreatePen(PS_SOLID, 2, COL_ENEMY);
                    SelectObject(hdc, penA);
                    SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, px + 4, py + 4, px + CELL_SIZE - 4, py + CELL_SIZE - 4);
                    DeleteObject(penA);
                }
            }

            if (board[y][x] != 0) {
                draw_pixel_piece(hdc, px, py, board[y][x]);
            }
        }
    }

    // Строка нотации партии под шахматной доской
    int not_x = OFFSET_X;
    int not_y = OFFSET_Y + BOARD_SIZE * CELL_SIZE + 8;
    int not_w = BOARD_SIZE * CELL_SIZE + 230;
    int not_h = 26;
    RECT not_rc = {not_x, not_y, not_x + not_w, not_y + not_h};
    HBRUSH n_bg = CreateSolidBrush(COL_PANEL);
    FillRect(hdc, &not_rc, n_bg);
    DeleteObject(n_bg);

    HPEN n_pen = CreatePen(PS_SOLID, 1, RGB(65, 78, 108));
    SelectObject(hdc, n_pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, not_x, not_y, not_x + not_w, not_y + not_h);
    DeleteObject(n_pen);

    char line_buf[128] = "LAST: ";
    if (notation_cnt == 0) {
        strcat(line_buf, "WAITING FOR FIRST TURN...");
    } else {
        int start_m = (notation_cnt > 3) ? (notation_cnt - 3) : 0;
        if (start_m > 0) strcat(line_buf, "... ");
        for (int i = start_m; i < notation_cnt; i++) {
            if (strlen(line_buf) + strlen(notation_log[i]) + 2 > 58) break;
            strcat(line_buf, notation_log[i]);
            if (i < notation_cnt - 1) strcat(line_buf, " ");
        }
    }
    draw_pixel_text(hdc, not_x + 8, not_y + 6, 2, RGB(215, 225, 245), 0, line_buf);

    draw_side_panel(hdc);
    draw_promotion_modal(hdc);

    // Финальная плашка результата при завершении партии (можно скрыть кнопкой REVIEW)
    if (game_over && !hide_gameover_modal) {
        int bx = OFFSET_X + 36;
        int by = OFFSET_Y + 145;
        int bw = 440;
        int bh = 215;

        RECT box = {bx, by, bx + bw, by + bh};
        HBRUSH m_bg = CreateSolidBrush(RGB(16, 20, 32));
        FillRect(hdc, &box, m_bg);
        DeleteObject(m_bg);

        COLORREF accent = COL_SEL;
        if (strcmp(result_title, "VICTORY!") == 0) accent = RGB(75, 220, 125);
        else if (strcmp(result_title, "DEFEAT!") == 0) accent = COL_ENEMY_HI;

        HPEN m_pen = CreatePen(PS_SOLID, 3, accent);
        SelectObject(hdc, m_pen);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, bx, by, bx + bw, by + bh);
        DeleteObject(m_pen);

        RECT r_tit = {bx, by + 18, bx + bw, by + 62};
        draw_pixel_text_centered(hdc, r_tit, 5, accent, 1, result_title[0] ? result_title : "GAME OVER");

        RECT r_det = {bx + 10, by + 74, bx + bw - 10, by + 102};
        draw_pixel_text_centered(hdc, r_det, 2, RGB(230, 238, 250), 1, result_detail);

        char turns_str[48];
        sprintf(turns_str, "TOTAL TURNS: %d", hist_len);
        RECT r_trn = {bx + 10, by + 106, bx + bw - 10, by + 130};
        draw_pixel_text_centered(hdc, r_trn, 2, RGB(155, 175, 210), 1, turns_str);

        RECT btn_again  = {bx + 16,  by + 146, bx + 150, by + 190};
        RECT btn_review = {bx + 158, by + 146, bx + 282, by + 190};
        RECT btn_menu   = {bx + 290, by + 146, bx + 424, by + 190};
        draw_retro_button(hdc, btn_again,  "PLAY AGAIN", RGB(45, 115, 185), COL_PLAYER_HI);
        draw_retro_button(hdc, btn_review, "REVIEW",     RGB(52, 130, 88),  RGB(145, 235, 180));
        draw_retro_button(hdc, btn_menu,   "MAIN MENU",  RGB(55, 65, 92),   COL_SEL);
    }

    DeleteObject(hFontSmall);
}


HICON create_runtime_8bit_icon() {
    const char* PAWN_16[16] = {
        "................",
        "......OOOO......",
        ".....OHHXXO.....",
        "....OHXXXXXO....",
        "....OHXXXXSO....",
        ".....OXXXSO.....",
        "....OHXXXXSO....",
        ".....OXXXSO.....",
        ".....OHXXSO.....",
        "....OHXXXXSO....",
        "....OHXXXXSO....",
        "...OHXXXXXXSO...",
        "..OHXXXXXXXXSO..",
        "..OSSSSSSSSSSO..",
        "...OOOOOOOOOO...",
        "................"
    };

    HDC hdcScreen = GetDC(NULL);
    HDC hdcColor  = CreateCompatibleDC(hdcScreen);
    HDC hdcMask   = CreateCompatibleDC(hdcScreen);
    HBITMAP hbmColor = CreateCompatibleBitmap(hdcScreen, 32, 32);
    HBITMAP hbmMask  = CreateBitmap(32, 32, 1, 1, NULL);

    SelectObject(hdcColor, hbmColor);
    SelectObject(hdcMask, hbmMask);

    HBRUSH brMask = CreateSolidBrush(RGB(0, 0, 0));
    RECT rFull = {0, 0, 32, 32};
    FillRect(hdcMask, &rFull, brMask);
    DeleteObject(brMask);

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            COLORREF col;
            if (x < 2 || x >= 30 || y < 2 || y >= 30) {
                col = COL_OUTLINE;
            } else {
                int qx = (x - 2) / 14;
                int qy = (y - 2) / 14;
                col = ((qx + qy) % 2 == 0) ? COL_LIGHT : COL_DARK;

                int sx = x / 2;
                int sy = (y - 1) / 2;
                if (sx >= 0 && sx < 16 && sy >= 0 && sy < 16) {
                    char ch = PAWN_16[sy][sx];
                    if (ch == 'O') col = COL_OUTLINE;
                    else if (ch == 'X') col = COL_PLAYER;
                    else if (ch == 'H') col = COL_PLAYER_HI;
                    else if (ch == 'S') col = COL_PLAYER_SH;
                }
            }
            SetPixel(hdcColor, x, y, col);
        }
    }

    ICONINFO ii = {0};
    ii.fIcon = TRUE;
    ii.hbmMask = hbmMask;
    ii.hbmColor = hbmColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hbmColor);
    DeleteObject(hbmMask);
    DeleteDC(hdcColor);
    DeleteDC(hdcMask);
    ReleaseDC(NULL, hdcScreen);
    return hIcon;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            SetTimer(hwnd, 1, 30, NULL);
            update_bg_music();
            return 0;

        case WM_TIMER:
            splash_ticks++;
            if (game_mode == MODE_NET || current_screen == SCREEN_NET) {
                net_poll(hwnd);
            }
            if (current_screen == SCREEN_SPLASH || current_screen == SCREEN_MENU) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_MOUSEMOVE: {
            int mx = LOWORD(lParam);
            int my = HIWORD(lParam);
            if (current_screen == SCREEN_MENU) {
                int prev = menu_hover_btn;
                menu_hover_btn = -1;
                if (mx >= 235 && mx <= 550) {
                    if (my >= 222 && my <= 274) menu_hover_btn = 0;
                    else if (my >= 288 && my <= 340) menu_hover_btn = 1;
                    else if (my >= 354 && my <= 406) menu_hover_btn = 2;
                }
                if (prev != menu_hover_btn) InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int mx = LOWORD(lParam);
            int my = HIWORD(lParam);

            if (current_screen == SCREEN_SPLASH) {
                play_sfx(SND_CLICK);
                current_screen = SCREEN_MENU;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            if (current_screen == SCREEN_MENU) {
                if (mx >= 235 && mx <= 550 && my >= 222 && my <= 274) {
                    play_sfx(SND_CLICK);
                    current_screen = SCREEN_MODES;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 235 && mx <= 550 && my >= 288 && my <= 340) {
                    play_sfx(SND_CLICK);
                    current_screen = SCREEN_OPTIONS;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 235 && mx <= 550 && my >= 354 && my <= 406) {
                    PostQuitMessage(0);
                } else if (mx >= 90 && mx <= 710 && my >= 526 && my <= 554) {
                    if (mx < 285) {
                        opt_ai_hard = !opt_ai_hard;
                    } else if (mx < 535) {
                        opt_piece_style = (total_piece_sets > 1) ? ((opt_piece_style + 1) % total_piece_sets) : 0;
                    } else {
                        opt_music = !opt_music;
                        update_bg_music();
                    }
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (current_screen == SCREEN_MODES) {
                if (mx >= 180 && mx <= 620 && my >= 145 && my <= 205) {
                    play_sfx(SND_CLICK);
                    net_cleanup();
                    game_mode = MODE_AI;
                    init_game();
                    current_screen = SCREEN_GAME;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 180 && mx <= 620 && my >= 230 && my <= 290) {
                    play_sfx(SND_CLICK);
                    net_cleanup();
                    game_mode = MODE_HOTSEAT;
                    init_game();
                    sprintf(status_text, "HOT-SEAT [BLUE TURN]: SELECT BLUE PIECE");
                    current_screen = SCREEN_GAME;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 180 && mx <= 620 && my >= 315 && my <= 375) {
                    play_sfx(SND_CLICK);
                    net_detect_local_ip();
                    current_screen = SCREEN_NET;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 250 && mx <= 550 && my >= 445 && my <= 495) {
                    play_sfx(SND_CLICK);
                    current_screen = SCREEN_MENU;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (current_screen == SCREEN_NET) {
                if (mx >= 210 && mx <= 590 && my >= 148 && my <= 202) {
                    play_sfx(SND_CLICK);
                    net_start_host();
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 210 && mx <= 590 && my >= 322 && my <= 376) {
                    play_sfx(SND_CLICK);
                    net_connect_to_host();
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 260 && mx <= 540 && my >= 468 && my <= 516) {
                    play_sfx(SND_CLICK);
                    net_cleanup();
                    current_screen = SCREEN_MODES;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (current_screen == SCREEN_OPTIONS) {
                if (mx >= 734 && mx <= 770 && my >= 18 && my <= 54) {
                    opt_music = !opt_music;
                    update_bg_music();
                    if (opt_sound) play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (mx >= 185 && mx <= 615 && my >= 70 && my <= 108) {
                    opt_sound = !opt_sound;
                    if (opt_sound) play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 185 && mx <= 615 && my >= 118 && my <= 156) {
                    opt_show_traces = !opt_show_traces;
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 185 && mx <= 615 && my >= 166 && my <= 204) {
                    opt_ai_hard = !opt_ai_hard;
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 185 && mx <= 615 && my >= 214 && my <= 252) {
                    opt_piece_style = (total_piece_sets > 1) ? ((opt_piece_style + 1) % total_piece_sets) : 0;
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 185 && mx <= 615 && my >= 262 && my <= 300) {
                    opt_color_theme = (opt_color_theme + 1) % 10;
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 185 && mx <= 615 && my >= 310 && my <= 348) {
                    opt_board_theme = (opt_board_theme + 1) % 6;
                    play_sfx(SND_CLICK);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (mx >= 260 && mx <= 540 && my >= 496 && my <= 540) {
                    play_sfx(SND_CLICK);
                    current_screen = SCREEN_MENU;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (current_screen != SCREEN_GAME) return 0;

            if (promo_active) {
                int bw = 340, bh = 150;
                int bx = OFFSET_X + (BOARD_SIZE * CELL_SIZE - bw) / 2;
                int by = OFFSET_Y + (BOARD_SIZE * CELL_SIZE - bh) / 2;
                int choices[4] = {5, 4, 3, 2};
                for (int i = 0; i < 4; i++) {
                    int rx = bx + 22 + i * 76;
                    int ry = by + 56;
                    if (mx >= rx && mx <= rx + 64 && my >= ry && my <= ry + 68) {
                        board[promo_y][promo_x] = choices[i];
                        promo_active = 0;
                        play_sfx(SND_CLICK);
                        if (notation_cnt > 0) {
                            char* slash = strchr(notation_log[notation_cnt - 1], '/');
                            if (slash) {
                                char rest[24];
                                strcpy(rest, slash);
                                *slash = '=';
                                *(slash + 1) = piece_letter(choices[i]);
                                strcpy(slash + 2, rest);
                            }
                        }
                        evaluate_endgame_and_checks("PAWN PROMOTED!");
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
                return 0;
            }

            int panel_x = OFFSET_X + BOARD_SIZE * CELL_SIZE + 20;
            int panel_y = OFFSET_Y;
            int panel_w = 210;
            int panel_h = BOARD_SIZE * CELL_SIZE;

            if (mx >= panel_x + 12 && mx <= panel_x + 198 &&
                my >= panel_y + 8 && my <= panel_y + 32) {
                play_sfx(SND_CLICK);
                net_cleanup();
                current_screen = SCREEN_MENU;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (mx >= panel_x + 12 && mx <= panel_x + 198 &&
                my >= panel_y + 38 && my <= panel_y + 62) {
                if (game_mode != MODE_NET) {
                    pop_history();
                    hs_phase = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (mx >= 734 && mx <= 770 &&
                my >= 18 && my <= 54) {
                opt_music = !opt_music;
                update_bg_music();
                if (opt_sound) play_sfx(SND_CLICK);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            if (game_over && notation_cnt > 0 &&
                mx >= panel_x + 10 && mx <= panel_x + panel_w - 10 &&
                my >= panel_y + panel_h - 30 && my <= panel_y + panel_h - 6) {
                copy_notation_to_clipboard(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            int log_y = panel_y + 232;
            int log_h = panel_h - 240 - (game_over ? 34 : 0);
            if (mx >= panel_x + 10 && mx <= panel_x + panel_w - 10 &&
                my >= log_y && my <= log_y + log_h) {
                if (my >= log_y + 4 && my <= log_y + 20) {
                    if (mx >= panel_x + panel_w - 48 && mx <= panel_x + panel_w - 31) {
                        if (notation_scroll > 0) notation_scroll--;
                        play_sfx(SND_CLICK);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    if (mx >= panel_x + panel_w - 29 && mx <= panel_x + panel_w - 12) {
                        notation_scroll++;
                        play_sfx(SND_CLICK);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
                if (game_mode != MODE_NET) {
                    int row_clicked = (my - (log_y + 25)) / 21;
                    int visible_rows = (log_h - 26) / 21;
                    if (row_clicked >= 0 && row_clicked < visible_rows) {
                        int target_idx = notation_scroll + row_clicked;
                        if (target_idx >= 0 && target_idx < notation_cnt) {
                            jump_to_history(target_idx);
                            hs_phase = 0;
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }
                    }
                }
                return 0;
            }

            if (game_over) {
                if (!hide_gameover_modal) {
                    int bx = OFFSET_X + 36;
                    int by = OFFSET_Y + 145;
                    if (my >= by + 146 && my <= by + 190) {
                        if (mx >= bx + 16 && mx <= bx + 150) {
                            play_sfx(SND_CLICK);
                            init_game();
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }
                        if (mx >= bx + 158 && mx <= bx + 282) {
                            play_sfx(SND_CLICK);
                            hide_gameover_modal = 1;
                            sprintf(status_text, "REVIEW MODE: CLICK ANY MOVE ON RIGHT PANEL");
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }
                        if (mx >= bx + 290 && mx <= bx + 424) {
                            play_sfx(SND_CLICK);
                            net_cleanup();
                            current_screen = SCREEN_MENU;
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }
                    }
                    return 0;
                } else {
                    int gx = (mx - OFFSET_X) / CELL_SIZE;
                    int gy = (my - OFFSET_Y) / CELL_SIZE;
                    if (in_bounds(gx, gy)) {
                        hide_gameover_modal = 0;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    return 0;
                }
            }

            int gx = (mx - OFFSET_X) / CELL_SIZE;
            int gy = (my - OFFSET_Y) / CELL_SIZE;

            if (!in_bounds(gx, gy)) return 0;

            if (sel_x != -1 && valid_moves[gy][gx]) {
                int sx = sel_x, sy = sel_y;
                sel_x = -1; sel_y = -1;
                memset(valid_moves, 0, sizeof(valid_moves));

                if (game_mode == MODE_HOTSEAT) {
                    if (hs_phase == 0) {
                        hs_bx1 = sx; hs_by1 = sy; hs_bx2 = gx; hs_by2 = gy;
                        hs_phase = 1;
                        play_sfx(SND_CLICK);
                        sprintf(status_text, "HOT-SEAT [RED TURN]: SELECT RED PIECE");
                    } else {
                        hs_phase = 0;
                        resolve_turn_explicit(hs_bx1, hs_by1, hs_bx2, hs_by2, sx, sy, gx, gy);
                    }
                } else if (game_mode == MODE_NET) {
                    my_mx1 = sx; my_my1 = sy; my_mx2 = gx; my_my2 = gy;
                    my_move_ready = 1;
                    net_send_move(sx, sy, gx, gy);
                    if (opp_move_ready) {
                        my_move_ready = 0;
                        opp_move_ready = 0;
                        if (net_is_host) resolve_turn_explicit(my_mx1, my_my1, my_mx2, my_my2, opp_mx1, opp_my1, opp_mx2, opp_my2);
                        else             resolve_turn_explicit(opp_mx1, opp_my1, opp_mx2, opp_my2, my_mx1, my_my1, my_mx2, my_my2);
                    } else {
                        play_sfx(SND_CLICK);
                        sprintf(status_text, "MOVE SENT! WAITING FOR OPPONENT...");
                    }
                } else {
                    resolve_turn(sx, sy, gx, gy);
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            int can_pick = 0;
            if (game_mode == MODE_AI) can_pick = (board[gy][gx] > 0);
            else if (game_mode == MODE_HOTSEAT) can_pick = (hs_phase == 0 ? board[gy][gx] > 0 : board[gy][gx] < 0);
            else if (game_mode == MODE_NET && !my_move_ready) can_pick = (net_is_host ? board[gy][gx] > 0 : board[gy][gx] < 0);

            if (can_pick) {
                sel_x = gx; sel_y = gy;
                calc_moves(gx, gy, valid_moves);
                play_sfx(SND_CLICK);
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                sel_x = -1; sel_y = -1;
                memset(valid_moves, 0, sizeof(valid_moves));
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (current_screen == SCREEN_GAME) {
                short delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta > 0 && notation_scroll > 0) notation_scroll--;
                else if (delta < 0) notation_scroll++;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_RBUTTONDOWN: {
            if (current_screen == SCREEN_GAME && !promo_active && game_mode != MODE_NET) {
                pop_history();
                hs_phase = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_CHAR: {
            if (current_screen == SCREEN_NET) {
                char ch = (char)wParam;
                int len = (int)strlen(net_ip_input);
                if (ch == '\b') {
                    if (len > 0) net_ip_input[len - 1] = '\0';
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if ((ch >= '0' && ch <= '9') || ch == '.') {
                    if (len < 15) {
                        net_ip_input[len] = ch;
                        net_ip_input[len + 1] = '\0';
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == 'M') {
                opt_music = !opt_music;
                update_bg_music();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (current_screen == SCREEN_SPLASH) {
                play_sfx(SND_CLICK);
                current_screen = SCREEN_MENU;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (current_screen == SCREEN_GAME) {
                if (wParam == VK_ESCAPE) {
                    play_sfx(SND_CLICK);
                    net_cleanup();
                    current_screen = SCREEN_MENU;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == 'Z' && !promo_active && game_mode != MODE_NET) {
                    pop_history();
                    hs_phase = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBM = CreateCompatibleBitmap(hdc, 800, 665);
            SelectObject(memDC, memBM);

            if (current_screen == SCREEN_SPLASH) draw_splash(memDC);
            else if (current_screen == SCREEN_MENU) draw_menu(memDC);
            else if (current_screen == SCREEN_OPTIONS) { draw_options(memDC); draw_pixel_music_button(memDC, 734, 18, 36, 36, opt_music); }
            else if (current_screen == SCREEN_MODES) draw_mode_select(memDC);
            else if (current_screen == SCREEN_NET) draw_net_lobby(memDC);
            else { draw_game(memDC); draw_pixel_music_button(memDC, 734, 18, 36, 36, opt_music); }

            BitBlt(hdc, 0, 0, 800, 665, memDC, 0, 0, SRCCOPY);
            DeleteObject(memBM);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            net_cleanup();
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    srand((unsigned int)time(NULL));
    init_game();

    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    load_external_piece_sets();
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconA(hInst, MAKEINTRESOURCEA(1));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "SyncChess8BitClass";
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA("SyncChess8BitClass", "SYNCHESS - 8-Bit Tactical Chess",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 795, 665, NULL, NULL, hInst, NULL);

    SetTimer(hwnd, 1, 30, NULL);
    play_sfx(SND_SPLASH);

    HICON hAppIcon = create_runtime_8bit_icon();
    SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hAppIcon);
    SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hAppIcon);
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
