#include <grrlib.h>
#include <wiiuse/wpad.h>
#include <asndlib.h>
#include <gccore.h>
#include <math.h>
#include <ogc/conf.h>
#include <ogc/video_types.h>
#include <ogc/lwp_watchdog.h>

#include <jansson.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "config.h"
#include "debug.h"
#include "cursor_sprsheet_png.h"
#include "cursor_clicky_png.h"
#include "icon_placeholder_png.h"
#include "Nunito_ttf.h"
#include "Nunito_Bold_ttf.h"

/*
hey im leaving the downloading shit to literally anybody else
im doing ux not web file management on a fucking wii im not paid for that
- posifurg
*/

static GRRLIB_texImg *Cursor = NULL;
static GRRLIB_texImg *Wallpaper = NULL;
static GRRLIB_texImg *CursorClick = NULL;
static GRRLIB_texImg *BanPlaceholder = NULL;
static GRRLIB_ttfFont *Nunito = NULL;
static GRRLIB_ttfFont *Nunito_Bold = NULL;
static bool widescreen = false;
static int selected_cat = 0;
static int cat_sizes[5] = {0};
static int cursor_press_fx_transp = 0x00;

static u32 fps_frames = 0;
static u32 fps_last_time = 0;
static int fps = 0;

extern int GRRLIB_InitTTF(void);

char* guierror = NULL;

void rounded_rectangle(int x, int y, int w, int h, int r, u32 color) {
    GRRLIB_Rectangle(x + r, y, w - 2 * r, h, color, true);
    GRRLIB_Rectangle(x, y + r, w, h - 2 * r, color, true);
    GRRLIB_Circle(x + r, y + r, r, color, true);
    GRRLIB_Circle(x + w - r - 1, y + r, r, color, true);
    GRRLIB_Circle(x + r, y + h - r - 1, r, color, true);
    GRRLIB_Circle(x + w - r - 1, y + h - r - 1, r, color, true);
}

void draw_cursor(int curframe, WPADData *fuck, bool Aheld) {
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
        
        #ifdef CENTER_GUIDE
            GRRLIB_Rectangle(x, y, 1, 1, 0xFFFFFFFF, true);
        #endif
    }
}

void set_cursor_press_fx(WPADData *fuck) {
    if (!fuck || !fuck->ir.valid) return;
    cursor_press_fx_transp = 0x99;
}


void draw_text(const char *text, int x, int y, u32 color, int type) {
    if (!Nunito) return;
    float size = (type == 1 ? 34.0f : 20.0f);
    GRRLIB_PrintfTTF(x, y, Nunito, text, size, color);
}

void draw_cursor_press_fx(WPADData *fuck) {
    if (!CursorClick || !fuck || !fuck->ir.valid || cursor_press_fx_transp <= 0) return;

    u32 click_color = 0xFFFFFF00 | (u32)cursor_press_fx_transp;
    GRRLIB_DrawImg(fuck->ir.x - (widescreen ? 10 : 13), fuck->ir.y - 13, CursorClick, 0, 0.4f * (widescreen ? 0.75f : 1.0f), 0.4f, click_color);
}

void draw_appbanner(int x, int y) {
    // wip
}

void draw_appcategory() {
    const int offset = widescreen ? 852 : 640;

    const char *categories[] = {
        "Demos",
        "Emulators",
        "Games",
        "Media",
        "Utilities"
    };

    const uint32_t colors[] = {
        0x1A5F76FF,
        0x1A7648FF,
        0x76681AFF,
        0x761A4FFF,
        0x1A5F76FF
    };

    for (int i = 0; i < 5; i++) {
        int x = 140 + (i - selected_cat) * offset;
        int center_x = 320 + (i - selected_cat) * offset;
        if(x > 640 || x < 0) continue;

        
//
        rounded_rectangle(
            x - 4, 116,
            368, 248,
            15,
            0xFFFFFFFF
        );

        rounded_rectangle( // there is NO reason this should stay 60fps
            x, 120,
            360, 240,
            15,
            colors[i]
        );

        draw_text(
            categories[i],
            (center_x - cat_sizes[i] / 2) + 2,
            152,
            0x000000FF,
            1
        );

        draw_text(
            categories[i],
            center_x - cat_sizes[i] / 2,
            150,
            0xFFFFFFFF,
            1
        );

        for (int c = 0; c < (widescreen ? 3 : 2); c++) {// c++ mentioned
            GRRLIB_DrawImg(
                (widescreen ? 172 : 182) + ((widescreen ? 100 : 150) * c), 225,
                BanPlaceholder, 0,
                (widescreen ? 0.75f : 1.0f), 1.0f,
                0xFFFFFFFF
            );
        }

        for (int c = 0; c < (widescreen ? 3 : 2); c++) {// FUCK YOU
            GRRLIB_DrawImg(
                (widescreen ? 172 : 182) + ((widescreen ? 100 : 150) * c), 285,
                BanPlaceholder, 0,
                (widescreen ? 0.75f : 1.0f), 1.0f,
                0xFFFFFFFF
            );
        }
    }
}

void draw_wallpaper(GRRLIB_texImg *wallpaper) {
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

    if(GRRLIB_InitTTF() != 0) { // We NEED to do this otherwise nunito will refuse to load
        guierror = "Failed to initialize text system!";
        return -1;
    }

    if(!Cursor) {
        guierror = "Failed to load cursor!";
        return -1;
    }

    Nunito = GRRLIB_LoadTTF(Nunito_ttf, Nunito_ttf_size);
    Nunito_Bold = GRRLIB_LoadTTF(Nunito_Bold_ttf, Nunito_Bold_ttf_size);
    if(!Nunito || !Nunito_Bold) {
        guierror = "Failed to load font(s)!";
        return -1;
    }

    cat_sizes[0] = GRRLIB_WidthTTF(Nunito_Bold, "Demos", 34);
    cat_sizes[1] = GRRLIB_WidthTTF(Nunito_Bold, "Emulators", 34);
    cat_sizes[2] = GRRLIB_WidthTTF(Nunito_Bold, "Games", 34);
    cat_sizes[3] = GRRLIB_WidthTTF(Nunito_Bold, "Media", 34);
    cat_sizes[4] = GRRLIB_WidthTTF(Nunito_Bold, "Utilities", 34);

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

    BanPlaceholder = GRRLIB_LoadTexture(icon_placeholder_png);
    if(!BanPlaceholder) {
        guierror = "Failed to load placeholder banner";
        return -2;
    }

    return 0;
}

#ifdef CENTER_GUIDE
void fps_update(void) {
    fps_frames++;

    u32 now = ticks_to_millisecs(gettime());

    if (fps_last_time == 0) {
        fps_last_time = now;
        return;
    }

    if (now - fps_last_time >= 1000) {
        fps = fps_frames;
        fps_frames = 0;
        fps_last_time = now;
    }
}

void draw_fps(void) {
    char fps_text[32];
    snprintf(fps_text, sizeof(fps_text), "FPS: %d", fps);

    draw_text(
        fps_text,
        10,
        10,
        0xFFFFFFFF,
        2
    );
}
#endif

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

        draw_wallpaper(Wallpaper);
        draw_appcategory();
        draw_cursor(curframe, fuck, Aheld);
        draw_cursor_press_fx(fuck);

        #ifdef CENTER_GUIDE
            GRRLIB_Rectangle(0, 240, 640, 1, 0xFFFFFFFF, true);
            GRRLIB_Rectangle(320, 0, 1, 480, 0xFFFFFFFF, true);
            GRRLIB_Rectangle(0, 120, 640, 1, 0x00FFFF77, true);
            GRRLIB_Rectangle(160, 0, 1, 480, 0x00FFFF77, true);
            GRRLIB_Rectangle(0, 360, 640, 1, 0x00FFFF77, true);
            GRRLIB_Rectangle(480, 0, 1, 480, 0x00FFFF77, true);

            fps_update();
            draw_fps();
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
    if (CursorClick) GRRLIB_FreeTexture(CursorClick);
    if (Nunito) GRRLIB_FreeTTF(Nunito);
    if (Nunito_Bold) GRRLIB_FreeTTF(Nunito_Bold);
    GRRLIB_Exit();
}