#include <grrlib.h>
#include <wiiuse/wpad.h>
#include <asndlib.h>
#include <gccore.h>
#include <ogc/conf.h>
#include <ogc/video_types.h>
#include <ogc/lwp_watchdog.h>
#include <sys/stat.h>

#include <jansson.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <dirent.h>

#include "config.h"
#include "debug.h"
#include "cursor_sprsheet_png.h"
#include "cursor_clicky_png.h"
#include "icon_placeholder_png.h"
#include "guide_png.h"
#include "libreshop_png.h"
#include "Nunito_ttf.h"
#include "Nunito_Bold_ttf.h"
#include "oggplayer.h"
#include "music_ogg.h"

/*
hey im leaving the downloading shit to literally anybody else
im doing ux not web file management on a fucking wii im not paid for that
- posifurg
*/

static GRRLIB_texImg *Cursor = NULL;
static GRRLIB_texImg *Wallpaper = NULL;
static GRRLIB_texImg *CursorClick = NULL;
static GRRLIB_texImg *BanPlaceholder = NULL;
static GRRLIB_texImg *Guide = NULL;
static GRRLIB_texImg *DemosIcons[100] = {NULL};
static GRRLIB_texImg *EmulatorsIcons[100] = {NULL};
static GRRLIB_texImg *GamesIcons[500] = {NULL};
static GRRLIB_texImg *MediaIcons[50] = {NULL};
static GRRLIB_texImg *UtilitiesIcons[500] = {NULL};
static GRRLIB_texImg *ChosenIcons[30] = {NULL};
static GRRLIB_texImg *libre_icon = NULL;
static GRRLIB_ttfFont *Nunito = NULL;
static GRRLIB_ttfFont *Nunito_Bold = NULL;
static bool widescreen = false;
static int selected_cat = 0;
static int cat_sizes[5] = {0};
static int cat_Xgoal[5] = {0};
static int click_fx_pos[2] = {0};
static int cursor_press_fx_transp = 0x00;
static int rect_destinationH = 240;
static int rect_H = 240;
static int curX = 0;
static int curY = 0;

#ifdef CENTER_GUIDE
static u32 fps_frames = 0;
static u32 fps_last_time = 0;
static int fps = 0;
#endif

extern int GRRLIB_InitTTF(void);
extern void logprint(int type, char* message);

char* guierror = NULL;

static int ExpoEaseOut(float from, float to, float strength) {
    if (strength == 1.0f) return to;
    return (to - from) * (1 - powf(2, -10 * strength)) + from;
}

void rounded_rectangle(int x, int y, int w, int h, int r, u32 color) {
    GRRLIB_Rectangle(x + r, y, w - 2 * r, h, color, true);
    GRRLIB_Rectangle(x, y + r, w, h - 2 * r, color, true);
    GRRLIB_Circle(x + r, y + r, r, color, true); // top left
    GRRLIB_Circle(x + w - r, y + r, r, color, true); // top right
    GRRLIB_Circle(x + r, y + h - r, r, color, true); // bottom left
    GRRLIB_Circle(x + w - r, y + h - r, r, color, true); // bottom right
}

void draw_cursor(int curframe, WPADData *fuck, bool Aheld, bool idleanim) {
    if (!Cursor) return;

    if (fuck && fuck->ir.valid) {
        curX = ExpoEaseOut(curX, fuck->ir.x, 0.04);
        curY = ExpoEaseOut(curY, fuck->ir.y, 0.04);
    
        GRRLIB_DrawPart(
            curX + (widescreen ? 257 : 202), curY + 53, // position on screen (from top left) - offset is needed. idk why its like this
            curframe * 120, Aheld ? 120 : idleanim ? 240 : 0, // position on texture (from top left)
            120, 120, // dimentions on texture
            Cursor, 0.0f, // sprite and rotation
            0.5f * (widescreen ? 0.75f : 1.0f), 0.5f, // scale of sprite, if 16:9 shrink width by 25%
            0xFFFFFFFF // color (just leave this theres no reason to change it)
        );
        
        #ifdef CENTER_GUIDE
            GRRLIB_Rectangle(fuck->ir.x, fuck->ir.y, 1, 1, 0xFFFFFFFF, true);
        #endif
    }
}

void set_cursor_press_fx(WPADData *fuck) {
    if (!fuck || !fuck->ir.valid) return;
    cursor_press_fx_transp = 0x99;
    click_fx_pos[0] = fuck->ir.x - (widescreen ? 10 : 13);
    click_fx_pos[1] = fuck->ir.y - 13;
}

void draw_text(const char *text, int x, int y, u32 color, int type) {
    if (!Nunito) return;
    float size = (type == 1 ? 34.0f : 20.0f);
    GRRLIB_PrintfTTF(x, y, Nunito, text, size, color);
}

void draw_cursor_press_fx(WPADData *fuck) {
    if (!CursorClick || !fuck || !fuck->ir.valid || cursor_press_fx_transp <= 0) return;

    u32 click_color = 0xFFFFFF00 | (u32)cursor_press_fx_transp;
    GRRLIB_DrawImg(click_fx_pos[0], click_fx_pos[1], CursorClick, 0, 0.4f * (widescreen ? 0.75f : 1.0f), 0.4f, click_color);
}

void draw_guide() {
    if(!Guide) return;

    GRRLIB_DrawImg(widescreen ? 426 : 360, 400, Guide, 0, (widescreen ? 0.75f : 1.0f) / 3, 0.33f, 0xFFFFFFFF);
}

void pullapps(void) { //  i am gona fucking cry
    char *folders[] = {"demos", "emulators", "games", "media", "utilities"};
    GRRLIB_texImg **five_huge_cocks[] = {DemosIcons, EmulatorsIcons, GamesIcons, MediaIcons, UtilitiesIcons}; // chickens. what else did you think i was talking about?

    for (int cat = 0; cat < 5; cat++) {
        char dirpath[PATH_MAX];
        snprintf(dirpath, sizeof(dirpath), "%s/cache/appicons/%s", APPS_DIR, folders[cat]);

        DIR *dir = opendir(dirpath);
        if (!dir) continue;

        struct dirent *entry;
        size_t found = 0;

        while ((entry = readdir(dir)) != NULL) { // penis SAKH FH AH FJH FH FAAHA  AHAFKFH KH FSAAKHFDAKHFKHAH  FHFHA H AH A HAH HAFKHAFKHFA HA HA AH AH AH AH AHH AH AH HAH A a AHA hah ah a ah ha AH ahha Haha ha ah aha ha ha ah ah h Ahsa hH  ha ha ha haH a hH h ha AH H Aha H Ah a HAH Aa HAH aH 
            size_t len = strlen(entry->d_name);
            if (len < 4 || strcmp(entry->d_name + len - 4, ".png"))
                continue;

            char fullpath[sizeof(dirpath) + sizeof(entry->d_name) + 1];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", dirpath, entry->d_name);

            GRRLIB_texImg *icon = GRRLIB_LoadTextureFromFile(fullpath);
            if (!icon) continue;

            if (icon->w != 128 || icon->h != 48) {
                GRRLIB_FreeTexture(icon);
                continue;
            }

            five_huge_cocks[cat][found++] = icon;
        }

        closedir(dir);

        for (size_t i = 0; i < 6 && i < found; i++) {
            size_t r = i + rand() % (found - i);

            GRRLIB_texImg *tmp = five_huge_cocks[cat][i];
            five_huge_cocks[cat][i] = five_huge_cocks[cat][r];
            five_huge_cocks[cat][r] = tmp;

            ChosenIcons[cat * 6 + i] = five_huge_cocks[cat][i];
        }
    }
}

void draw_appcategory() {
    const int offset = widescreen ? 852 : 640;
    rect_H = ExpoEaseOut(rect_H, rect_destinationH, 0.01);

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
        0x666666FF
    };

    for (int i = 0; i < 5; i++) {
        int x = 140 + (i - selected_cat) * offset;
        int center_x = 320 + (i - selected_cat) * offset;
        if(x > 640 || x < 0) continue;

        
//
        rounded_rectangle(
            x - 4, (rect_H / 2) - 4,
            368, rect_H + 8,
            15,
            0xFFFFFF99
        );

        rounded_rectangle( // there is NO reason this should stay 60fps
            x, rect_H / 2,
            360, rect_H,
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
            rounded_rectangle(
                (widescreen ? 182 : 194) + ((widescreen ? 100 : 150) * c) - 2, 223,
                widescreen ? 81 : 107, 43,
                2,
                0x000000FF
            );

            GRRLIB_DrawImg(
                ((widescreen ? 182 : 194) + ((widescreen ? 100 : 150) * c)), 225,
                (ChosenIcons[c + i * 6] ? ChosenIcons[c + i * 6] : BanPlaceholder), 0,
                (widescreen ? (0.75f * 0.8f) : 0.8f), 0.8f,
                0xFFFFFFFF
            );
        }

        for (int c = 0; c < (widescreen ? 3 : 2); c++) {// fuck
            rounded_rectangle(
                (widescreen ? 182 : 194) + ((widescreen ? 100 : 150) * c) - 2, 283,
                widescreen ? 81 : 107, 43,
                2,
                0x000000FF
            );

            GRRLIB_DrawImg(
                (widescreen ? 182 : 194) + ((widescreen ? 100 : 150) * c), 285,
                (ChosenIcons[c + (widescreen ? 3 : 2) + i * 6] ? ChosenIcons[c + (widescreen ? 3 : 2) + i * 6] : BanPlaceholder), 0,
                (widescreen ? (0.75f * 0.8f) : 0.8f), 0.8f,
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
    bool err = false;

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

    char fipath[strlen(APPS_DIR) + 16];
    strcpy(fipath, APPS_DIR);
    strcat(fipath, "/wallpaper.png");

    struct stat st;
    if (stat(fipath, &st) == 0 && st.st_size > 6 * 1024 * 1024) {
        logprint(2, "Warning: Bad image size, wallpaper.png is too large (> 6MB).\n");
        err = true;
    }

    Wallpaper = GRRLIB_LoadTextureFromFile(fipath);

    if (Wallpaper) {
        int ww = Wallpaper->w;
        int hh = Wallpaper->h;
        if (!((ww == 640 || ww == 852) && hh == 480)) {
            GRRLIB_FreeTexture(Wallpaper);
            Wallpaper = NULL;
            logprint(2, "Warning: Bad image resolution, expected 640x480 or 852x480.\n");
            err = true;
        }
    }

    CursorClick = GRRLIB_LoadTexture(cursor_clicky_png);
    if(!CursorClick) {
        logprint(2, "Failed to load cursor click effect.\n");
        err = true;
    }

    BanPlaceholder = GRRLIB_LoadTexture(icon_placeholder_png);
    if(!BanPlaceholder) {
        logprint(2, "Failed to load placeholder banner.\n");
        err = true;
    }

    Guide = GRRLIB_LoadTexture(guide_png);
    if(!Guide) {
        logprint(2, "Failed to load button guide.\n");
        err = true;
    }

    libre_icon = GRRLIB_LoadTexture(libreshop_png);
    if(!libre_icon) {
        logprint(2, "Failed to load LibreShop icon.\n");
        err = true;
    }

    for (int i = 0; i < 5; i++) {
        cat_Xgoal[i] = 140 + i * widescreen ? 852 : 640;
    }

    srand(time(NULL));

    return err ? -2 : 0;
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
    ASND_Init();
    ASND_Pause(0);
    WPAD_Init();
    WPAD_SetVRes(WPAD_CHAN_0, 640, 480);
    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);

    PlayOgg(music_ogg, music_ogg_size, 0, OGG_INFINITE_TIME);
    pullapps();

    int a_variable = 0;
    int curframe = 0;
    int heh = 0;
    int idletime = 0;
    bool Aheld = false;
    WPADData prev = {0};

    while (1) {
        WPAD_ScanPads();
        WPADData *fuck = WPAD_Data(0);

        a_variable++;
        Aheld = (fuck && (fuck->btns_h & WPAD_BUTTON_A)) != 0;

        if (a_variable >= 8) {
            curframe++;
            if(curframe >= 8) { curframe = 0; heh++; }
            if(heh >= 20) { idletime = 8; heh = 0; } // this is how long itll take to actually do the fidgeting animation
            if(idletime != 0) idletime--;
            a_variable = 0;
        }

        if (cursor_press_fx_transp > 0) cursor_press_fx_transp -= 0x08;

        if (fuck && !(prev.btns_h & WPAD_BUTTON_RIGHT) && (fuck->btns_h & WPAD_BUTTON_RIGHT)) selected_cat++;
        if (fuck && !(prev.btns_h & WPAD_BUTTON_LEFT) && (fuck->btns_h & WPAD_BUTTON_LEFT)) selected_cat--;
        if (selected_cat < 0) selected_cat = 0;
        if (selected_cat > 4) selected_cat = 4;

        if (fuck && !(prev.btns_h & WPAD_BUTTON_A) && (fuck->btns_h & WPAD_BUTTON_A)) set_cursor_press_fx(fuck);

        if (fuck && !(prev.btns_h & WPAD_BUTTON_2) && (fuck->btns_h & WPAD_BUTTON_2)) {
            rect_destinationH = rect_destinationH == 240 ? 360 : 240;
        }

        draw_wallpaper(Wallpaper);
        draw_appcategory();
        draw_guide();
        if (libre_icon) GRRLIB_DrawImg(0, 0, libre_icon, 0, widescreen ? (0.6f * 0.75f) : 0.6f, 1.0f, 0xFFFFFFFF);
        draw_cursor(curframe, fuck, Aheld, (idletime != 0));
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

        if (fuck && (fuck->btns_h || fuck->btns_d)) {
            if (fuck->btns_d & WPAD_BUTTON_HOME) break;
        }

        if (fuck) prev = *fuck;
        else prev = (WPADData){0}; // i dont know why i used memset for this
    }
}

/\
*//*//\
*/*//\
**//*/\
**//**\
//*/ */\
 /*/ */

void clean_gui() {
    if (Cursor) GRRLIB_FreeTexture(Cursor);
    if (Wallpaper) GRRLIB_FreeTexture(Wallpaper);
    if (CursorClick) GRRLIB_FreeTexture(CursorClick);
    if (Nunito) GRRLIB_FreeTTF(Nunito);
    if (Nunito_Bold) GRRLIB_FreeTTF(Nunito_Bold);
    for (int i = 0; i < sizeof(DemosIcons) / sizeof(DemosIcons[0]); i++) {
    	if (DemosIcons[i]) {
        	GRRLIB_FreeTexture(DemosIcons[i]);
        	DemosIcons[i] = NULL;
    	}
	}
    for (int i = 0; i < sizeof(EmulatorsIcons) / sizeof(EmulatorsIcons[0]); i++) {
    	if (EmulatorsIcons[i]) {
        	GRRLIB_FreeTexture(EmulatorsIcons[i]);
        	EmulatorsIcons[i] = NULL;
    	}
	}
    for (int i = 0; i < sizeof(GamesIcons) / sizeof(GamesIcons[0]); i++) {
    	if (GamesIcons[i]) {
        	GRRLIB_FreeTexture(GamesIcons[i]);
        	GamesIcons[i] = NULL;
    	}
	}
    for (int i = 0; i < sizeof(MediaIcons) / sizeof(MediaIcons[0]); i++) {
    	if (MediaIcons[i]) {
        	GRRLIB_FreeTexture(MediaIcons[i]);
        	MediaIcons[i] = NULL;
    	}
	}
    for (int i = 0; i < sizeof(UtilitiesIcons) / sizeof(UtilitiesIcons[0]); i++) {
    	if (UtilitiesIcons[i]) {
        	GRRLIB_FreeTexture(UtilitiesIcons[i]);
        	UtilitiesIcons[i] = NULL;
    	}
	}
    ASND_End();
    GRRLIB_Exit();
}