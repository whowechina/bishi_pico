/*
 * Controller Config and Runtime Data
 * WHowe <github.com/whowechina>
 * 
 * Config is a global data structure that stores all the configuration
 * Runtime is something to share between files.
 */

#include "config.h"
#include "savedata.h"
#include <stdio.h>
#include <string.h>

#include "tusb.h"

bishi_cfg_t *bishi_cfg;

static bishi_cfg_t default_cfg = {
    .spin = {
        .units_per_turn = 80,
        .reversed = false,
    },
    .light = {
        .level = 128,
    },
    .sn = 0,
    .hid = {
        .joy = true,
        .key = false,
        .map = {
            { HID_KEY_SPACE, HID_KEY_ARROW_LEFT, HID_KEY_ARROW_DOWN, HID_KEY_ARROW_RIGHT },
            { HID_KEY_2, HID_KEY_F, HID_KEY_G, HID_KEY_H },
            { HID_KEY_3, HID_KEY_J, HID_KEY_K, HID_KEY_L },
            { HID_KEY_0, HID_KEY_U, HID_KEY_I, HID_KEY_O },
        },
    },
};

bishi_runtime_t bishi_runtime;

static void config_loaded()
{
    uint8_t *hid = (uint8_t *)&bishi_cfg->hid;
    if (hid[0] > 1 || hid[1] > 1) {
        bishi_cfg->hid.joy = true;
        bishi_cfg->hid.key = false;
        printf("Invalid HID mode; restored joystick mode.\n");
        config_changed();
    } else if (!bishi_cfg->hid.joy && !bishi_cfg->hid.key) {
        bishi_cfg->hid.joy = true;
        config_changed();
    }
    if (memchr(bishi_cfg->hid.map, 0x00, sizeof(bishi_cfg->hid.map)) ||
        memchr(bishi_cfg->hid.map, 0xff, sizeof(bishi_cfg->hid.map))) {
        printf("Invalid keyboard mapping; restored defaults.\n");
        config_reset_key_map();
    } else {
        for (int player = 0; player < 4; player++) {
            for (int button = 0; button < 4; button++) {
                uint8_t code = bishi_cfg->hid.map[player][button];
                if ((code < HID_KEY_A) ||
                    (code > HID_KEY_SELECT && code < HID_KEY_CONTROL_LEFT) ||
                    (code > HID_KEY_GUI_RIGHT && code != KEY_MAPPING_NONE)) {
                    bishi_cfg->hid.map[player][button] = default_cfg.hid.map[player][button];
                    config_changed();
                }
            }
        }
    }
    if (bishi_cfg->spin.units_per_turn < 20) {
        bishi_cfg->spin.units_per_turn = 80;
        config_changed();
    }
    if (bishi_cfg->sn == 0) {
        bishi_cfg->sn = savedata_id_32();
        config_changed();
    }
}

void config_changed()
{
    savedata_save(false);
}

void config_reset_key_map()
{
    memcpy(bishi_cfg->hid.map, default_cfg.hid.map, sizeof(bishi_cfg->hid.map));
    config_changed();
}

void config_factory_reset()
{
    *bishi_cfg = default_cfg;
    savedata_save(true);
}

void config_init()
{
    bishi_cfg = (bishi_cfg_t *)savedata_alloc(sizeof(*bishi_cfg), &default_cfg, config_loaded);
}
