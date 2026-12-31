/* What the browser demo leaves out, and how it names the keys. Included by main.c. */

#define OPEN_KARTS  3
#define FIRST_TRACK 1
#define HOME        KARTSEL
#define SIMPLE      1
#define TITLE_LINE  "DEMO - NOT THE FULL GAME"
#define TITLE_KEY   "PRESS ENTER"
#define KART_KEYS   CROSS_ "RACE   " SIDES_ "KART   " TRIANGLE_ "BACK"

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
