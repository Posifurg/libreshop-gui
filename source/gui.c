#include <grrlib.h>
#include <wiiuse/wpad.h>
#include <gccore.h>
#include <math.h>
#include <ogc/conf.h>
#include <ogc/video_types.h>

#include <jansson.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "config.h"
#include "cursor_sprsheet_png.h"
#include "cursor_clicky_png.h"

/*
hey im leaving the downloading shit to literally anybody else
im doing ux not web file management on a fucking wii im not paid for that
- posifurg
*/

static GRRLIB_texImg *Cursor = NULL;
static GRRLIB_texImg *Wallpaper = NULL;
static GRRLIB_texImg *CursorClick = NULL;
static bool widescreen = false;
static int selected_cat = 0;
static int cursor_press_fx_transp = 0x00;
char* guierror = NULL;

int rounded_rectangle(int x, int y, int w, int h, int r, u32 color) {
    GRRLIB_Rectangle(x + r, y, w - 2 * r, h, color, true);
    GRRLIB_Rectangle(x, y + r, w, h - 2 * r, color, true);
    GRRLIB_Circle(x + r, y + r, r, color, true);
    GRRLIB_Circle(x + w - r - 1, y + r, r, color, true);
    GRRLIB_Circle(x + r, y + h - r - 1, r, color, true);
    GRRLIB_Circle(x + w - r - 1, y + h - r - 1, r, color, true);
    return 0;
}

void draw_cursor(int curframe, bool widescreen, WPADData *fuck, bool Aheld) {
    if (!Cursor) return;

    if (fuck && fuck->ir.valid) {
        int x = fuck->ir.x;
        int y = fuck->ir.y;
    
        GRRLIB_DrawPart(
            x + (widescreen ? 92 : 82), y + 82, // position on screen (from top left) - offset is needed
            curframe * 240, Aheld ? 240 : 0, // position on texture (from top left)
            240, 240, // dimentions on texture
            Cursor, 0.0f, // sprite and rotation
            0.25f * (widescreen ? 0.75f : 1.0f), 0.25f, // scale of sprite, if 16:9 shrink width by 25%
            0xFFFFFFFF // color (just leave this theres no reason to change it)
        );
        
        // GRRLIB_Rectangle(x, y, 1, 1, 0xFFFFFFFF, true); // for position debugging
    }
}

void set_cursor_press_fx(WPADData *fuck) {
    if (!fuck || !fuck->ir.valid) return;
    cursor_press_fx_transp = 0x99;
}

void draw_cursor_press_fx(WPADData *fuck, bool widescreen) {
    if (!CursorClick || !fuck || !fuck->ir.valid || cursor_press_fx_transp <= 0) return;

    u32 click_color = 0xFFFFFF00 | (u32)cursor_press_fx_transp;
    GRRLIB_DrawImg(fuck->ir.x - (widescreen ? 10 : 14), fuck->ir.y - 14, CursorClick, 0, 0.4f * (widescreen ? 0.75f : 1.0f), 0.4f, click_color);
}

void draw_appcategory(bool widescreen) {
    int offset = (widescreen ? 852 : 640);
    rounded_rectangle(140 - (selected_cat * (widescreen ? 852 : 640)), 120, 360, 240, 15, 0x00AAAAFF); // demos
    rounded_rectangle((140 + offset) - (selected_cat * (widescreen ? 852 : 640)), 120, 360, 240, 15, 0x00AA00FF); // emulators
    rounded_rectangle((140 + offset * 2) - (selected_cat * (widescreen ? 852 : 640)), 120, 360, 240, 15, 0xAAAA00FF); // games
    rounded_rectangle((140 + offset * 3) - (selected_cat * (widescreen ? 852 : 640)), 120, 360, 240, 15, 0xAA0000FF); // media
    rounded_rectangle((140 + offset * 4) - (selected_cat * (widescreen ? 852 : 640)), 120, 360, 240, 15, 0x00AAAAFF); // utilities
}

void draw_wallpaper(bool widescreen, GRRLIB_texImg *wallpaper) {
    if (!wallpaper) {
        GRRLIB_FillScreen(0x000033FF);
        return;
    }

    bool wp_iswidescreen = wallpaper->w == 852;

    if (wp_iswidescreen == widescreen) {
        GRRLIB_DrawImg(0, 0, wallpaper, 0, widescreen ? 0.75f : 1.0f, 1.0f, 0xFFFFFFFF);
        return;
    }

    if (wp_iswidescreen && !widescreen) {
        GRRLIB_DrawImg((640 - 852) / 2, 0, wallpaper, 0, 1.0f, 1.0f, 0xFFFFFFFF);
        return;
    }

    GRRLIB_DrawImg(0, 0, wallpaper, 0, 852.0f / 640.0f, 1.0f, 0xFFFFFFFF);
}

int load_gui() {
    widescreen = CONF_GetAspectRatio() == CONF_ASPECT_16_9;
    Cursor = GRRLIB_LoadTexture(cursor_sprsheet_png);
    if(!Cursor) {
        guierror = "Failed to load cursor!";
        return -1;
    }

    char wppath[strlen(APPS_DIR) + 16];
    strcpy(wppath, APPS_DIR);
    strcat(wppath, "/wallpaper.png");

    struct stat st;
    if (stat(wppath, &st) == 0 && st.st_size > 6 * 1024 * 1024) {
        guierror = "Bad image size, wallpaper.png is too large (> 6MB)";
        return -2;
    }

    Wallpaper = GRRLIB_LoadTextureFromFile(wppath);

    if (Wallpaper) {
        int ww = Wallpaper->w;
        int hh = Wallpaper->h;
        if (!((ww == 640 || ww == 852) && hh == 480)) {
            GRRLIB_FreeTexture(Wallpaper);
            Wallpaper = NULL;
            guierror = "Bad image resolution, expected 640x480 or 852x480";
            return -2;
        }
    }

    CursorClick = GRRLIB_LoadTexture(cursor_clicky_png);
    if(!CursorClick) {
        guierror = "Failed to load cursor click effect";
        return -2;
    }

    return 0;
}

void start_gui(json_t* config, char* user_agent) {
    GRRLIB_Init();
    WPAD_Init();
    WPAD_SetVRes(WPAD_CHAN_0, 640, 480);
    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);

    int flippyflip = 0;
    int curframe = 0;
    bool Aheld = false;
    WPADData prev = {0};

    while (1) {
        WPAD_ScanPads();
        WPADData *fuck = WPAD_Data(0);

        flippyflip++;
        Aheld = (fuck && (fuck->btns_h & WPAD_BUTTON_A)) != 0;

        if (flippyflip >= 8) {
            curframe = !curframe;
            flippyflip = 0;
        }

        if (cursor_press_fx_transp > 0) cursor_press_fx_transp -= 0x08;

        if (fuck && !(prev.btns_h & WPAD_BUTTON_RIGHT) && (fuck->btns_h & WPAD_BUTTON_RIGHT)) selected_cat++;
        if (fuck && !(prev.btns_h & WPAD_BUTTON_LEFT) && (fuck->btns_h & WPAD_BUTTON_LEFT)) selected_cat--;
        if (selected_cat < 0) selected_cat = 0;
        if (selected_cat > 4) selected_cat = 4;

        if (fuck && !(prev.btns_h & WPAD_BUTTON_A) && (fuck->btns_h & WPAD_BUTTON_A)) set_cursor_press_fx(fuck);

        draw_wallpaper(widescreen, Wallpaper);
        draw_appcategory(widescreen);
        draw_cursor(curframe, widescreen, fuck, Aheld);
        draw_cursor_press_fx(fuck, widescreen);


        #ifndef CENTER_GUIDE
            GRRLIB_Rectangle(0, 240, 640, 1, 0xFFFFFFFF, true);
            GRRLIB_Rectangle(320, 0, 1, 480, 0xFFFFFFFF, true);
            GRRLIB_Rectangle(0, 120, 640, 1, 0x00FFFF77, true);
            GRRLIB_Rectangle(160, 0, 1, 480, 0x00FFFF77, true);
            GRRLIB_Rectangle(0, 360, 640, 1, 0x00FFFF77, true);
            GRRLIB_Rectangle(480, 0, 1, 480, 0x00FFFF77, true);
        #endif

        GRRLIB_Render();

        if (fuck && (fuck->btns_h || fuck->btns_d)) { /**//**//**//**//*/**//**//**///**/ */ */
            if (fuck->btns_d & WPAD_BUTTON_HOME) break;
        }

        if (fuck) prev = *fuck;
        else memset(&prev, 0, sizeof(prev));
    }
}

void clean_gui() {
    if (Cursor) GRRLIB_FreeTexture(Cursor);
    if (Wallpaper) GRRLIB_FreeTexture(Wallpaper);
    GRRLIB_Exit();
}