#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <ctype.h>

#include "pico/stdio.h"
#include "pico/stdlib.h"

#include "config.h"
#include "savedata.h"
#include "cli.h"
#include "commands.h"

#include "spin.h"

#include "usb_descriptors.h"
#include "tusb.h"

#define SENSE_LIMIT_MAX 9
#define SENSE_LIMIT_MIN -9

static void disp_light()
{
    printf("[Light]\n");
    printf("  Level: %d.\n", bishi_cfg->light.level);
}

static void disp_spin()
{
    printf("[Spin]\n");
    printf("  Units Per Turn: %d.\n", bishi_cfg->spin.units_per_turn);
    printf("  Spinner: %s, %s.\n", spin_present() ? "OK" : "ERROR",
            bishi_cfg->spin.reversed ? "Reversed" : "Forward");
}

static void disp_hid()
{
    printf("[HID]\n  Joy: %s, Key: %s.\n",
           bishi_cfg->hid.joy ? "on" : "off",
           bishi_cfg->hid.key ? "on" : "off");
}

static void disp_key_map(void);

void handle_display(int argc, char *argv[])
{
    const char *usage = "Usage: display [light|spin|hid]\n";
    if (argc > 1) {
        printf(usage);
        return;
    }

    if (argc == 0) {
        disp_light();
        disp_spin();
        disp_hid();
        disp_key_map();
        return;
    }

    const char *choices[] = {"light", "spin", "hid" };
    switch (cli_match_prefix(choices, count_of(choices), argv[0])) {
        case 0:
            disp_light();
            break;
        case 1:
            disp_spin();
            break;
        case 2:
            disp_hid();
            disp_key_map();
            break;
        default:
            printf(usage);
            break;
    }
}

static void handle_hid(int argc, char *argv[])
{
    const char *usage = "Usage: hid <joy|key|both>\n";
    if (argc != 1) {
        printf("%s", usage);
        return;
    }

    const char *choices[] = { "joy", "key", "both" };
    int mode = cli_match_prefix(choices, count_of(choices), argv[0]);
    if (mode < 0) {
        printf("%s", usage);
        return;
    }

    bishi_cfg->hid.joy = mode != 1;
    bishi_cfg->hid.key = mode != 0;
    config_changed();
    disp_hid();
}

static const struct {
    const char *name;
    uint8_t code;
} key_names[] = {
    { "NONE", KEY_MAPPING_NONE },
    { "SPACE", HID_KEY_SPACE }, { "ENTER", HID_KEY_ENTER },
    { "ESC", HID_KEY_ESCAPE }, { "ESCAPE", HID_KEY_ESCAPE },
    { "TAB", HID_KEY_TAB }, { "BACKSPACE", HID_KEY_BACKSPACE },
    { "LEFT", HID_KEY_ARROW_LEFT }, { "DOWN", HID_KEY_ARROW_DOWN },
    { "RIGHT", HID_KEY_ARROW_RIGHT }, { "UP", HID_KEY_ARROW_UP },
    { "INSERT", HID_KEY_INSERT }, { "DELETE", HID_KEY_DELETE },
    { "HOME", HID_KEY_HOME }, { "END", HID_KEY_END },
    { "PAGE_UP", HID_KEY_PAGE_UP }, { "PAGE_DOWN", HID_KEY_PAGE_DOWN },
    { "CAPS_LOCK", HID_KEY_CAPS_LOCK }, { "NUM_LOCK", HID_KEY_NUM_LOCK },
    { "SCROLL_LOCK", HID_KEY_SCROLL_LOCK }, { "PRINT_SCREEN", HID_KEY_PRINT_SCREEN },
    { "PAUSE", HID_KEY_PAUSE },
    { "MINUS", HID_KEY_MINUS }, { "EQUAL", HID_KEY_EQUAL },
    { "BRACKET_LEFT", HID_KEY_BRACKET_LEFT }, { "BRACKET_RIGHT", HID_KEY_BRACKET_RIGHT },
    { "BACKSLASH", HID_KEY_BACKSLASH }, { "SEMICOLON", HID_KEY_SEMICOLON },
    { "APOSTROPHE", HID_KEY_APOSTROPHE }, { "GRAVE", HID_KEY_GRAVE },
    { "COMMA", HID_KEY_COMMA }, { "PERIOD", HID_KEY_PERIOD },
    { "SLASH", HID_KEY_SLASH },
    { "KEYPAD_DIVIDE", HID_KEY_KEYPAD_DIVIDE }, { "KEYPAD_MULTIPLY", HID_KEY_KEYPAD_MULTIPLY },
    { "KEYPAD_SUBTRACT", HID_KEY_KEYPAD_SUBTRACT }, { "KEYPAD_ADD", HID_KEY_KEYPAD_ADD },
    { "KEYPAD_ENTER", HID_KEY_KEYPAD_ENTER }, { "KEYPAD_DECIMAL", HID_KEY_KEYPAD_DECIMAL },
    { "KEYPAD_0", HID_KEY_KEYPAD_0 }, { "KEYPAD_1", HID_KEY_KEYPAD_1 },
    { "KEYPAD_2", HID_KEY_KEYPAD_2 }, { "KEYPAD_3", HID_KEY_KEYPAD_3 },
    { "KEYPAD_4", HID_KEY_KEYPAD_4 }, { "KEYPAD_5", HID_KEY_KEYPAD_5 },
    { "KEYPAD_6", HID_KEY_KEYPAD_6 }, { "KEYPAD_7", HID_KEY_KEYPAD_7 },
    { "KEYPAD_8", HID_KEY_KEYPAD_8 }, { "KEYPAD_9", HID_KEY_KEYPAD_9 },
    { "APPLICATION", HID_KEY_APPLICATION },
    { "CTRL_L", HID_KEY_CONTROL_LEFT }, { "CTRL_R", HID_KEY_CONTROL_RIGHT },
    { "SHIFT_L", HID_KEY_SHIFT_LEFT }, { "SHIFT_R", HID_KEY_SHIFT_RIGHT },
    { "ALT_L", HID_KEY_ALT_LEFT }, { "ALT_R", HID_KEY_ALT_RIGHT },
    { "GUI_L", HID_KEY_GUI_LEFT }, { "GUI_R", HID_KEY_GUI_RIGHT },
    { "CTRL", HID_KEY_CONTROL_LEFT }, { "CONTROL", HID_KEY_CONTROL_LEFT },
    { "SHIFT", HID_KEY_SHIFT_LEFT }, { "ALT", HID_KEY_ALT_LEFT },
    { "GUI", HID_KEY_GUI_LEFT },
};

static void copy_uppercase(char *dest, const char *src)
{
    while (*src) {
        *dest++ = toupper((unsigned char)*src++);
    }
    *dest = '\0';
}

static bool keycode_from_name(const char *name, uint8_t *code)
{
    size_t len = strlen(name);
    if (len == 1) {
        int c = name[0];
        if (c >= 'A' && c <= 'Z') {
            *code = HID_KEY_A + c - 'A';
            return true;
        }
        if (c >= '0' && c <= '9') {
            *code = c == '0' ? HID_KEY_0 : HID_KEY_1 + c - '1';
            return true;
        }
    } else if (len <= 3 && name[0] == 'F') {
        int number = cli_extract_non_neg_int(name + 1, 0);
        if (number >= 1 && number <= 24) {
            *code = number <= 12 ? HID_KEY_F1 + number - 1 : HID_KEY_F13 + number - 13;
            return true;
        }
    }

    for (size_t i = 0; i < count_of(key_names); i++) {
        if (strcmp(name, key_names[i].name) == 0) {
            *code = key_names[i].code;
            return true;
        }
    }
    return false;
}

static void print_keycode(uint8_t code)
{
    if (code >= HID_KEY_A && code <= HID_KEY_Z) {
        printf("%c", 'A' + code - HID_KEY_A);
    } else if (code >= HID_KEY_1 && code <= HID_KEY_9) {
        printf("%c", '1' + code - HID_KEY_1);
    } else if (code == HID_KEY_0) {
        printf("0");
    } else if (code >= HID_KEY_F1 && code <= HID_KEY_F12) {
        printf("F%d", code - HID_KEY_F1 + 1);
    } else if (code >= HID_KEY_F13 && code <= HID_KEY_F24) {
        printf("F%d", code - HID_KEY_F13 + 13);
    } else {
        for (size_t i = 0; i < count_of(key_names); i++) {
            if (code == key_names[i].code) {
                printf("%s", key_names[i].name);
                return;
            }
        }
        printf("0x%02X", code);
    }
}

static void disp_key_map(void)
{
    for (int player = 0; player < 4; player++) {
        printf("  P%d:", player + 1);
        for (int button = 0; button < 4; button++) {
            printf(" ");
            print_keycode(bishi_cfg->hid.map[player][button]);
        }
        printf("\n");
    }
}

static void print_key_mapping(int player, int button)
{
    printf("  P%d%c: ", player + 1, 'A' + button);
    print_keycode(bishi_cfg->hid.map[player][button]);
    printf("\n");
}

static void handle_key(int argc, char *argv[])
{
    const char *usage = "Usage: key [P<1..4><A..D> [key]]\n"
                        "       key reset\n"
                        "  Example: key P1A SPACE\n";
    if (argc == 0) {
        printf("%s", usage);

        // List key names
        printf("  key: NONE");
        for (char c = 'A'; c <= 'Z'; c++) {
            printf(", %c", c);
        }
        for (char c = '0'; c <= '9'; c++) {
            printf(", %c", c);
        }
        for (int i = 1; i <= 24; i++) {
            printf(", F%d", i);
        }
        for (size_t i = 1; i < count_of(key_names); i++) {
            printf(", %s", key_names[i].name);
        }
        printf("\n");
        return;
    }

    if ((argc == 1) && (strncasecmp("reset", argv[0], strlen(argv[0])) == 0)) {
        config_reset_key_map();
        disp_key_map();
        return;
    }

    if (argc > 2 || strlen(argv[0]) != 3) {
        printf("%s", usage);
        return;
    }

    char slot[4];
    copy_uppercase(slot, argv[0]);
    if (slot[0] != 'P' || slot[1] < '1' || slot[1] > '4' ||
        slot[2] < 'A' || slot[2] > 'D') {
        printf("%s", usage);
        return;
    }

    int player = slot[1] - '1';
    int button = slot[2] - 'A';
    if (argc == 2) {
        char name[strlen(argv[1]) + 1];
        copy_uppercase(name, argv[1]);
        uint8_t code;
        if (!keycode_from_name(name, &code)) {
            printf("Unknown key: %s\n", argv[1]);
            return;
        }
        bishi_cfg->hid.map[player][button] = code;
        config_changed();
    }
    print_key_mapping(player, button);
}

static int fps[2];
void fps_count(int core)
{
    static uint32_t last[2] = {0};
    static int counter[2] = {0};

    counter[core]++;

    uint32_t now = time_us_32();
    if (now - last[core] < 1000000) {
        return;
    }
    last[core] = now;
    fps[core] = counter[core];
    counter[core] = 0;
}

static void handle_level(int argc, char *argv[])
{
    const char *usage = "Usage: level <0..255>\n";
    if (argc != 1) {
        printf(usage);
        return;
    }

    int level = cli_extract_non_neg_int(argv[0], 0);
    if ((level < 0) || (level > 255)) {
        printf(usage);
        return;
    }

    bishi_cfg->light.level = level;
    config_changed();
    disp_light();
}

static void handle_spin_rate(const char *rate)
{
    const char *usage = "Usage: spin <units_per_turn>\n"
                        "  units_per_turn: 20..255\n";
    int units = cli_extract_non_neg_int(rate, 0);
    if ((units < 20) || (units > 255)) {
        printf(usage);
        return;
    }

    bishi_cfg->spin.units_per_turn = units;
    config_changed();
    disp_spin();
}

static void handle_spin(int argc, char *argv[])
{
    const char *usage = "Usage: spin rate <units_per_turn>\n"
                        "       spin <normal|reverse>\n"
                        "  units_per_turn: 20..255\n";

    if (argc < 1) {
        printf(usage);
        return;
    }

    const char *choices[] = { "normal", "reversed", "rate" };
    int match = cli_match_prefix(choices, count_of(choices), argv[0]);
    if (match < 0) {
        printf(usage);
        return;
    }

    if (match < 2) {
        if (argc == 1) {
            bishi_cfg->spin.reversed = (match == 1);
            config_changed();
            disp_spin();
        } else {
            printf(usage);
        }
        return;
    }

    if ((match == 2) && (argc == 2)) {
        handle_spin_rate(argv[1]);
        return;
    }

    printf(usage);
}

static void handle_theme(int argc, char *argv[])
{
    const char *usage = "Usage: theme [0..6]\n";
    if (argc == 0) {
        theme_list_print();
        return;
    }

    if (argc != 1) {
        printf(usage);
        return;
    }

    int theme = cli_extract_non_neg_int(argv[0], 0);
    if ((theme < 0) || (theme > 6)) {
        printf(usage);
        return;
    }

    bishi_cfg->theme = theme;
    config_changed();
    printf("Theme set to %d.\n", theme);
}

static void handle_save()
{
    savedata_save(true);
}

static void handle_factory_reset()
{
    config_factory_reset();
    printf("Factory reset done.\n");
}

void commands_init()
{
    cli_register("display", handle_display, "Display all config.");
    cli_register("level", handle_level, "Set LED brightness level.");
    cli_register("spin", handle_spin, "Set spin rate.");
    cli_register("hid", handle_hid, "Set HID mode.");
    cli_register("key", handle_key, "List keys or set keyboard mappings.");
    cli_register("theme", handle_theme, "Set theme.");
    cli_register("save", handle_save, "Save config to flash.");
    cli_register("factory", handle_factory_reset, "Reset everything to default.");
}
