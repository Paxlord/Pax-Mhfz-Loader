#include "mod_options.h"

#include <MinHook.h>
#include <Windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ModManager.h"
#include "globals.h"
#include "loader_api.h"
#include "log.h"
#include "patch.h"
#include "settings.h"

extern PaxLoaderApi loader_api;

DWORD hge_count_imm_addy[4] = {0x135340C, 0x135372C, 0x1353B6A, 0x135316C};
DWORD hge_submove_town_op_addy = 0x1353C29;
DWORD hge_submove_quest_op_addy = 0x1353C20;
DWORD hge_subdraw_op_addy = 0x13534ED;
DWORD hge_help_index_map_addy = 0x16176D0;

DWORD hge_menu_list_draw_addy = 0x1345930;
DWORD hge_draw_frame_list_addy = 0x971420;
DWORD hge_draw_common_pattern_addy = 0x96BE60;
DWORD hge_set_trnsl_mode_addy = 0xB705E0;
DWORD hge_flfnt_locate_addy = 0x14DE870;
DWORD hge_font_print_addy = 0xB70CF0;
DWORD hge_se_req_addy = 0xB42EF0;

DWORD hge_main_menu_list_addy = 0x19FA398;
DWORD hge_mod_page_frame_addy = 0x1884B4C;
DWORD hge_setting_page_frame_addy = 0x1A42F6C;
DWORD hge_mhfpac_addy = 0xE77DCCC;
DWORD hge_menu_state_addy = 0xEC9E140;
DWORD hge_fmc_addy = 0xE80D530;
DWORD hge_help_line_addy = 0xED79A10;
DWORD hge_font_struct_addy = 0xE3CBD64;
DWORD hge_screen_width_addy = 0xEBEE5A0;
DWORD hge_menu_offset_x_addy = 0x19B5F28;

DWORD lge_count_imm_addy[4] = {0x133381C, 0x1333B3C, 0x1333F7A, 0x133357C};
DWORD lge_submove_town_op_addy = 0x1334039;
DWORD lge_submove_quest_op_addy = 0x1334030;
DWORD lge_subdraw_op_addy = 0x13338FD;
DWORD lge_help_index_map_addy = 0x162BA88;

DWORD lge_menu_list_draw_addy = 0x1325D20;
DWORD lge_draw_frame_list_addy = 0x953710;
DWORD lge_draw_common_pattern_addy = 0x94E150;
DWORD lge_set_trnsl_mode_addy = 0xB52710;
DWORD lge_flfnt_locate_addy = 0x14B7FD0;
DWORD lge_font_print_addy = 0xB52E20;
DWORD lge_se_req_addy = 0xB25460;

DWORD lge_main_menu_list_addy = 0x1A0AC58;
DWORD lge_mod_page_frame_addy = 0x1898F00;
DWORD lge_setting_page_frame_addy = 0x1A53814;
DWORD lge_mhfpac_addy = 0x5B460A4;
DWORD lge_menu_state_addy = 0x6064660;
DWORD lge_fmc_addy = 0x5BD5900;
DWORD lge_help_line_addy = 0x613F270;
DWORD lge_font_struct_addy = 0x57941A4;
DWORD lge_screen_width_addy = 0x5FB4AB0;
DWORD lge_menu_offset_x_addy = 0x19C9A80;

struct FrameList {
    short x;
    short y;
    BYTE char_width;
    BYTE char_height;
    BYTE columns;
    BYTE rows;
    BYTE margin_x;
    BYTE margin_y;
    WORD flags;
    DWORD separator_colour;
    DWORD frame_colour;
    DWORD text_colour;
    DWORD cursor_colour;
    const char** labels;
};

struct Fmc {
    WORD state;
    WORD sub_state;
};

struct HelpLine {
    BYTE on;
    BYTE table;
    WORD index;
};

struct ListCursor {
    int cursor;
    int top;
    int count;
};

enum {
    GAME_ENTRIES = 13,
    MOD_ENTRY = GAME_ENTRIES,
    MENU_ENTRIES = GAME_ENTRIES + 1,
    FMC_ENTRIES = 16,
    LABEL_ROWS = 6,
    MENU_HELP_TABLE = 4,
    MHFPAC_MENU_LABELS = 453,
    MHFPAC_HELP_TABLES = 1049,
    MENU_STATE_FLAGS = 40,
    MENU_STATE_DRAW_CALLBACK = 1100,
    MENU_FADE_LIST = 1,
    MENU_SUB_DRAW = 2,
    FONT_CHAR_WIDTH = 24,
    FONT_CHAR_HEIGHT = 25,
    FONT_COLOUR_MODE = 136,
    FONT_COLOUR = 133072,
};

enum {
    KEY_CONFIRM = 0x20,
    KEY_CANCEL = 0x40,
    KEY_RIGHT = 0x400,
    KEY_LEFT = 0x800,
    KEY_DOWN = 0x1000,
    KEY_UP = 0x2000,
};

enum {
    SOUND_CONFIRM = 0x13,
    SOUND_BACK = 0x14,
    SOUND_CURSOR = 0x17,
};

enum {
    MAX_MODS = 256,
    MENU_HELP_INDEX = 0xFE,
    SETTING_HELP_INDEX = 0x100,
    HELP_COUNT = SETTING_HELP_INDEX + ARRAYSIZE(settings),
};

enum {
    MAX_ROWS = 12,
    FIRST_ROW_Y = 23,
    ROW_HEIGHT = 22,
    CHAR_WIDTH = 9,
    CHAR_SIZE = 18,
    VALUE_COLUMN = 248,
    ARROW_PATTERN = 34,
};

typedef void(__fastcall* t_flfnt_locate)(int x, int y);
typedef int(__cdecl* t_font_print)(const char* format, ...);

static void* draw_frame_list;
static void* draw_common_pattern;
static void* set_trnsl_mode;
static t_flfnt_locate flfnt_locate;
static t_font_print font_print;
static void* se_req;

static FrameList* main_menu_list;
static FrameList* mod_page_frame;
static FrameList* setting_page_frame;
static void*** mhfpac;
static BYTE** menu_state;
static Fmc* fmc;
static HelpLine* help_line;
static BYTE** font_struct;
static int* screen_width;
static float* menu_offset_x;

static BYTE* mhfdll_offset_by_edition(DWORD hge, DWORD lge) {
    return (BYTE*)OffsetByDll(loader_api.edition == PAX_LGE ? lge : hge);
}

static void game_sound(int id) {
    __asm {
		push 0
		push 0
		mov edi, id
		call se_req
		add esp, 8
    }
}

static void game_set_text_mode() {
    __asm {
		mov eax, 5
		mov ecx, 4
		call set_trnsl_mode
    }
}

static void game_draw_frame_list(FrameList* frame, const char* title, int selected) {
    __asm {
		push selected
		push title
		mov eax, frame
		xor ecx, ecx
		call draw_frame_list
		add esp, 8
    }
}

static void game_draw_arrow(int x, int y, int left, DWORD colour) {
    float scale = 1.0f;
    __asm {
		push colour
		push left
		push 0
		push scale
		push scale
		push 0
		push y
		push x
		push ARROW_PATTERN
		mov eax, 1
		call draw_common_pattern
		add esp, 36
    }
}

static void draw_text(int x, int y, DWORD colour, const char* text) {
    BYTE* font = *font_struct;
    font[FONT_CHAR_WIDTH] = CHAR_SIZE;
    font[FONT_CHAR_HEIGHT] = CHAR_SIZE;
    *(DWORD*)(font + FONT_COLOUR_MODE) = 0;
    *(DWORD*)(font + FONT_COLOUR) = colour;
    flfnt_locate(x, y);
    font_print("%s", text);
}

static void start_sub_screen() {
    *(WORD*)(*menu_state + MENU_STATE_FLAGS) |= MENU_FADE_LIST | MENU_SUB_DRAW;
    *(DWORD*)(*menu_state + MENU_STATE_DRAW_CALLBACK) = 0;
}

static const char* menu_label = "Mod Options";
static const char* menu_help = "Mod Options";
static const char* help_table[HELP_COUNT];

static HMODULE mods[MAX_MODS];
static const char* mod_names[MAX_MODS];
static int shown_settings[ARRAYSIZE(settings)];
static ListCursor mod_page;
static ListCursor setting_page;
static int on_setting_page;

static void move_cursor(ListCursor* page, int keys) {
    if (!(keys & (KEY_UP | KEY_DOWN)))
        return;

    int step = (keys & KEY_UP) ? -1 : 1;
    page->cursor = (page->cursor + step + page->count) % page->count;
    if (page->cursor < page->top)
        page->top = page->cursor;
    if (page->cursor >= page->top + MAX_ROWS)
        page->top = page->cursor - MAX_ROWS + 1;
    game_sound(SOUND_CURSOR);
}

static int visible_rows(ListCursor* page) {
    int rows = page->count - page->top;
    return rows < MAX_ROWS ? rows : MAX_ROWS;
}

static int next_value(Setting* setting, int direction) {
    int value = *setting->value;
    if (setting->type == SETTING_TOGGLE)
        return !value;
    if (setting->type == SETTING_CHOICE)
        return (value + direction + setting->count) % setting->count;
    return value + direction * setting->step;
}

static void value_text(Setting* setting, char* text, int size) {
    if (setting->type == SETTING_TOGGLE)
        snprintf(text, size, "%s", *setting->value ? "On" : "Off");
    else if (setting->type == SETTING_CHOICE)
        snprintf(text, size, "%s", setting->choices[*setting->value]);
    else
        snprintf(text, size, "%d", *setting->value);
}

static int find_mod(HMODULE module) {
    for (int i = 0; i < mod_page.count; i++) {
        if (mods[i] == module)
            return i;
    }
    return -1;
}

static void open_mod_page() {
    mod_page = {};
    for (int i = 0; i < setting_count; i++) {
        if (find_mod(settings[i].mod) >= 0 || mod_page.count == MAX_MODS)
            continue;
        mods[mod_page.count] = settings[i].mod;
        mod_names[mod_page.count] = ModManager::GetInstance()->ModDisplayNameForModule(settings[i].mod);
        mod_page.count++;
    }
    on_setting_page = 0;
}

static void open_setting_page() {
    setting_page = {};
    for (int i = 0; i < setting_count; i++) {
        if (settings[i].mod == mods[mod_page.cursor])
            shown_settings[setting_page.count++] = i;
    }
    on_setting_page = 1;
}

static void show_setting_help(int slot, Setting* setting) {
    help_table[SETTING_HELP_INDEX + slot] = setting->description ? setting->description : "";
    help_line->index = (WORD)(SETTING_HELP_INDEX + slot);
}

static int move_mod_page(int keys) {
    help_line->index = MENU_HELP_INDEX;
    if (keys & KEY_CANCEL)
        return KEY_CANCEL;
    if (mod_page.count == 0)
        return 0;

    move_cursor(&mod_page, keys);
    if (keys & KEY_CONFIRM) {
        game_sound(SOUND_CONFIRM);
        open_setting_page();
    }
    return 0;
}

static int move_setting_page(int keys) {
    if (keys & KEY_CANCEL) {
        game_sound(SOUND_BACK);
        on_setting_page = 0;
        help_line->index = MENU_HELP_INDEX;
        return 0;
    }

    move_cursor(&setting_page, keys);

    int index = shown_settings[setting_page.cursor];
    Setting* setting = &settings[index];
    if (keys & (KEY_LEFT | KEY_RIGHT)) {
        int before = *setting->value;
        settings_set(index, next_value(setting, (keys & KEY_LEFT) ? -1 : 1));
        if (*setting->value != before)
            game_sound(SOUND_CURSOR);
    }

    show_setting_help(setting_page.cursor, setting);
    return 0;
}

static int __cdecl sub_move(int keys) {
    if (fmc->sub_state == 0) {
        start_sub_screen();
        fmc->sub_state = 1;
        open_mod_page();
    }

    if (on_setting_page)
        return move_setting_page(keys);
    return move_mod_page(keys);
}

static const char* blank_labels[MAX_ROWS + 1];

static FrameList draw_frame(FrameList* base, float x, const char* title, int rows, int selected) {
    FrameList frame = *base;
    frame.x = (short)(*screen_width + x - *menu_offset_x);
    frame.rows = (BYTE)rows;
    frame.labels = blank_labels + MAX_ROWS - rows;
    game_draw_frame_list(&frame, title, selected);
    return frame;
}

static int row_y(FrameList* frame, int row) {
    return frame->y + FIRST_ROW_Y + ROW_HEIGHT * row;
}

static float angle_to_radians(WORD angle) {
    return angle * 9.58738e-5f;
}

static int pulse_frame;

static void draw_value_arrows(int x, int y, int width) {
    WORD angle = (WORD)(pulse_frame << 10);
    int green = (int)(sinf(angle_to_radians(angle)) * 48.0f) + 175;
    DWORD colour = 0xF0200020 | (green << 8);
    game_draw_arrow(x, y, 1, colour);
    game_draw_arrow(x + width, y, 0, colour);
}

static void draw_mod_page() {
    if (mod_page.count == 0) {
        FrameList frame = draw_frame(mod_page_frame, 395.0f, menu_label, 1, -1);
        draw_text(frame.x, row_y(&frame, 0), 0xFFFFFFFF, "No mod settings");
        return;
    }

    int rows = visible_rows(&mod_page);
    FrameList frame = draw_frame(mod_page_frame, 395.0f, menu_label, rows, mod_page.cursor - mod_page.top);
    for (int i = 0; i < rows; i++)
        draw_text(frame.x, row_y(&frame, i), 0xFFFFFFFF, mod_names[mod_page.top + i]);
}

static void draw_setting_page() {
    int rows = visible_rows(&setting_page);
    FrameList frame = draw_frame(setting_page_frame, 305.0f, mod_names[mod_page.cursor], rows, -1);

    for (int i = 0; i < rows; i++) {
        int row = setting_page.top + i;
        Setting* setting = &settings[shown_settings[row]];
        int y = row_y(&frame, i);
        draw_text(frame.x, y, 0xFFFFFFFF, setting->label);

        char text[64];
        value_text(setting, text, sizeof(text));
        int width = CHAR_WIDTH * (int)strlen(text);
        int value_x = frame.x + VALUE_COLUMN - width / 2;
        draw_text(value_x, y, 0xFFFFFF50, text);

        if (row == setting_page.cursor)
            draw_value_arrows(value_x, y, width);
    }
}

static void __cdecl sub_draw() {
    game_set_text_mode();
    pulse_frame++;

    if (on_setting_page)
        draw_setting_page();
    else
        draw_mod_page();
}

static const char* label_rows[LABEL_ROWS][MENU_ENTRIES + 1];

static void swap_help_table() {
    const char*** help_tables = (const char***)(*mhfpac)[MHFPAC_HELP_TABLES];
    if (help_tables[MENU_HELP_TABLE] == help_table)
        return;

    const char** game_table = help_tables[MENU_HELP_TABLE];
    for (int i = 0; i < MENU_HELP_INDEX && game_table[i]; i++)
        help_table[i] = game_table[i];
    help_table[MENU_HELP_INDEX] = menu_help;
    help_tables[MENU_HELP_TABLE] = help_table;
}

static void swap_label_row(FrameList* list) {
    const char** game_rows = (const char**)(*mhfpac)[MHFPAC_MENU_LABELS];
    int offset = (int)(list->labels - game_rows);
    if (offset < 0 || offset >= LABEL_ROWS * GAME_ENTRIES || offset % GAME_ENTRIES != 0)
        return;

    int row = offset / GAME_ENTRIES;
    if (!label_rows[row][0]) {
        for (int i = 0; i < GAME_ENTRIES; i++)
            label_rows[row][i] = game_rows[row * GAME_ENTRIES + i];
        label_rows[row][MOD_ENTRY] = menu_label;
    }
    list->labels = label_rows[row];
}

static void __cdecl on_menu_list_draw(FrameList* list) {
    if (list != main_menu_list)
        return;
    swap_help_table();
    swap_label_row(list);
}

static void* menu_list_draw;

static void __declspec(naked) hk_menu_list_draw() {
    __asm {
		pushad
		push ecx
		call on_menu_list_draw
		add esp, 4
		popad
		jmp menu_list_draw
    }
}

static void* submove_town[FMC_ENTRIES];
static void* submove_quest[FMC_ENTRIES];
static void* subdraw[FMC_ENTRIES];

static void add_menu_handler(void** table, BYTE* op, void* handler) {
    void** game_table = *(void***)op;
    for (int i = 0; i < GAME_ENTRIES; i++)
        table[i] = game_table[i];
    table[MOD_ENTRY] = handler;

    DWORD address = (DWORD)table;
    patch_write_bytes(op, &address, 4);
}

void mod_options_install() {
    draw_frame_list = mhfdll_offset_by_edition(hge_draw_frame_list_addy, lge_draw_frame_list_addy);
    draw_common_pattern = mhfdll_offset_by_edition(hge_draw_common_pattern_addy, lge_draw_common_pattern_addy);
    set_trnsl_mode = mhfdll_offset_by_edition(hge_set_trnsl_mode_addy, lge_set_trnsl_mode_addy);
    flfnt_locate = (t_flfnt_locate)mhfdll_offset_by_edition(hge_flfnt_locate_addy, lge_flfnt_locate_addy);
    font_print = (t_font_print)mhfdll_offset_by_edition(hge_font_print_addy, lge_font_print_addy);
    se_req = mhfdll_offset_by_edition(hge_se_req_addy, lge_se_req_addy);

    main_menu_list = (FrameList*)mhfdll_offset_by_edition(hge_main_menu_list_addy, lge_main_menu_list_addy);
    mod_page_frame = (FrameList*)mhfdll_offset_by_edition(hge_mod_page_frame_addy, lge_mod_page_frame_addy);
    setting_page_frame = (FrameList*)mhfdll_offset_by_edition(hge_setting_page_frame_addy, lge_setting_page_frame_addy);
    mhfpac = (void***)mhfdll_offset_by_edition(hge_mhfpac_addy, lge_mhfpac_addy);
    menu_state = (BYTE**)mhfdll_offset_by_edition(hge_menu_state_addy, lge_menu_state_addy);
    fmc = (Fmc*)mhfdll_offset_by_edition(hge_fmc_addy, lge_fmc_addy);
    help_line = (HelpLine*)mhfdll_offset_by_edition(hge_help_line_addy, lge_help_line_addy);
    font_struct = (BYTE**)mhfdll_offset_by_edition(hge_font_struct_addy, lge_font_struct_addy);
    screen_width = (int*)mhfdll_offset_by_edition(hge_screen_width_addy, lge_screen_width_addy);
    menu_offset_x = (float*)mhfdll_offset_by_edition(hge_menu_offset_x_addy, lge_menu_offset_x_addy);

    for (int i = 0; i < MAX_ROWS; i++)
        blank_labels[i] = "";

    BYTE entry_count = MENU_ENTRIES;
    for (int i = 0; i < ARRAYSIZE(hge_count_imm_addy); i++)
        patch_write_bytes(mhfdll_offset_by_edition(hge_count_imm_addy[i], lge_count_imm_addy[i]), &entry_count, 1);

    add_menu_handler(submove_town, mhfdll_offset_by_edition(hge_submove_town_op_addy, lge_submove_town_op_addy), sub_move);
    add_menu_handler(submove_quest, mhfdll_offset_by_edition(hge_submove_quest_op_addy, lge_submove_quest_op_addy), sub_move);
    add_menu_handler(subdraw, mhfdll_offset_by_edition(hge_subdraw_op_addy, lge_subdraw_op_addy), sub_draw);

    BYTE help_index = MENU_HELP_INDEX;
    patch_write_bytes(mhfdll_offset_by_edition(hge_help_index_map_addy, lge_help_index_map_addy) + MOD_ENTRY, &help_index, 1);

    BYTE* target = mhfdll_offset_by_edition(hge_menu_list_draw_addy, lge_menu_list_draw_addy);
    MH_STATUS status = MH_CreateHook(target, hk_menu_list_draw, &menu_list_draw);
    MH_EnableHook(target);
    log_line("Mod Options entry installed: list hook %s", MH_StatusToString(status));
}
