/* What the browser demo leaves out, and how it names the keys. Included by main.c. */

#define OPEN_TRACKS 3
#define KART_KEYS   CROSS_ "NEXT  " SIDES_ "KART  " UPDOWN_ "LIVERY  " TRIANGLE_ "BACK"
#define TITLE_LINE  "BROWSER DEMO"
#define TITLE_KEY   "PRESS ENTER"
#define ABOUT_OPTIONS "RULES - SOUND - SCREEN"
#define ABOUT_SCREEN  "VOLUME - MINIMAP - WEATHER"
#define CREDIT_1    "FULL GAME FOR PLAYSTATION"
#define CREDIT_2    "GITHUB.COM/HERO902/KART82K"

/* The browser calls main() once per picture instead of letting it loop. */
#define FRAMES_DUE  web_steps
#define RESUMED     web_running++
#define ONE_FRAME   1

static int web_steps = 1, web_running;
int main(void);

int web_driving(void) { return state == RACE; }

void web_frame(int steps)
{
    web_steps = steps;
    sharp = 1;
    main();
}

void web_pause(void)
{
    if (state == RACE) state = PAUSE, pause_row = 0;
}

static int hidden(int row)
{
    if (state == MAIN) return row == GRAND_PRIX || row == DUEL;
    if (state == OPTIONS) return row == 2 || row == 3;
    if (state == SCREEN_SETUP) return row == 2 || row == 6 || row == 7;
    return 0;
}

static int slot(int row)
{
    int n = 0;
    for (int i = 0; i < row; i++) n += !hidden(i);
    return n;
}

static const char *key_name(int kind) { return kind == 1 ? "ENTER" : kind == 3 ? "ESC" : 0; }

static int icon_width(int kind) { return key_name(kind) ? text_width(key_name(kind), SMALL) + 12 : 14; }

static int key_icon(int x, int y, int kind)
{
    const char *name = key_name(kind);
    if (!name) return 0;
    int w = text_width(name, SMALL) + 6;
    gfx_rect(x, y - 2, w, 15, RGB(116, 130, 214));
    gfx_rect(x + 1, y - 1, w - 2, 12, RGB(40, 50, 130));
    text(x + 3, y, name, SMALL, YELLOW);
    return 1;
}
