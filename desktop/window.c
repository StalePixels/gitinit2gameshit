/* The SDL side: the window, the sound, the keyboard, mouse and joypads, the
 * speed, and the program's start. With SP_DESKTOP_FRAMES set there is no
 * window, no sound device and no wait between frames (docs/desktop.md,
 * "Running without a window").
 *
 * The program runs in a thread of its own. At each frame it stops while the
 * main thread shows the frame. A program that does not come to a frame in
 * time, because it works for long, or watches a variable that its interrupt
 * handler changes, or ends in an empty loop, gets what a Next gives it: the
 * main thread shows the frame, and a signal interrupts the program's thread
 * to run the handler.
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"

uint8_t sp_host_key_rows[8];
uint8_t sp_host_key;
uint8_t sp_host_joy[2];
uint8_t sp_host_mouse_x, sp_host_mouse_y, sp_host_mouse_buttons;
uint8_t sp_host_font[768];

void sp_host_reset(void);
void sp_host_assets(void);          /* written by sp.py desktop build: the data of the banks */
int sp_program_main();             /* the program's main, int or void */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioStream *audio;
static SDL_Gamepad *pads[2];
static uint32_t pixels[SP_HOST_WIDTH * SP_HOST_HEIGHT];
static float mouse_x, mouse_y;

static long stop_frame;             /* 0: a window; else the last frame of a run without one */
static const char *script;          /* the rest of SP_DESKTOP_KEYS */
#define LATE_MS  5                  /* in a run without a window, how long a frame can take */

static pthread_t program;
static SDL_Semaphore *started, *frame_ready, *frame_shown;
static SDL_AtomicInt ended;         /* the program returned from main */
static SDL_IOStream *wav;
static Uint32 wav_bytes;

static void fail(const char *what)
{
    SDL_Log("%s: %s", what, SDL_GetError());
    exit(1);
}

/* ------------------------------------------------------------ keyboard */

/* The keys of each half row, from bit 0. 1 is CAPS SHIFT, 2 is SYMBOL SHIFT. */
static const char *const rows[8] = {
    "\001zxcv", "asdfg", "qwert", "12345", "09876", "poiuy", "\015lkjh", " \002mnb"
};

static uint8_t held_by[8][5];       /* how many host keys hold each key down */

static void matrix(char key, bool down)
{
    int row;
    const char *at;

    for (row = 0; row < 8; ++row) {
        at = key ? strchr(rows[row], key) : NULL;
        if (!at)
            continue;
        if (down)
            ++held_by[row][at - rows[row]];
        else if (held_by[row][at - rows[row]])
            --held_by[row][at - rows[row]];
        if (held_by[row][at - rows[row]])
            sp_host_key_rows[row] |= (uint8_t)(1 << (at - rows[row]));
        else
            sp_host_key_rows[row] &= (uint8_t)~(1 << (at - rows[row]));
    }
}

static void key_event(SDL_Keycode key, SDL_Scancode scancode, SDL_Keymod mod, bool down)
{
    static const struct { SDL_Keycode key; char digit; uint8_t code; } edit[] = {
        { SDLK_BACKSPACE, '0', 12 }, { SDLK_LEFT, '5', 8 }, { SDLK_RIGHT, '8', 9 },
        { SDLK_DOWN, '6', 10 }, { SDLK_UP, '7', 11 }
    };
    static SDL_Keycode last;
    SDL_Keycode shifted;
    uint8_t code = 0;
    size_t i;

    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) { matrix('\001', down); return; }
    if (key == SDLK_LCTRL || key == SDLK_RCTRL || key == SDLK_LALT) { matrix('\002', down); return; }
    if (key == SDLK_KP_ENTER)
        key = SDLK_RETURN;
    for (i = 0; i < SDL_arraysize(edit); ++i)
        if (key == edit[i].key) {
            matrix('\001', down);
            matrix(edit[i].digit, down);
            code = edit[i].code;
        }
    if (!code) {
        if (key == SDLK_RETURN)
            code = 13;
        else if (key >= 32 && key < 127) {
            shifted = SDL_GetKeyFromScancode(scancode, mod & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS), false);
            code = (uint8_t)(shifted >= 32 && shifted < 127 ? shifted : key);
        } else
            return;
        matrix((char)(code == 13 ? 13 : key), down);
    }
    if (down) {
        sp_host_key = code;
        last = key;
    } else if (key == last) {
        sp_host_key = 0;
    }
}

/* ------------------------------------------------------------ events */

static void pad_event(const SDL_GamepadButtonEvent *e)
{
    static const struct { Uint8 button, bit; } map[] = {
        { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x01 }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x02 },
        { SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x04 }, { SDL_GAMEPAD_BUTTON_DPAD_UP, 0x08 },
        { SDL_GAMEPAD_BUTTON_SOUTH, 0x10 }, { SDL_GAMEPAD_BUTTON_EAST, 0x20 },
        { SDL_GAMEPAD_BUTTON_WEST, 0x40 }, { SDL_GAMEPAD_BUTTON_START, 0x80 }
    };
    size_t i;
    int n;

    for (n = 0; n < 2; ++n)
        if (pads[n] && SDL_GetGamepadID(pads[n]) == e->which)
            for (i = 0; i < SDL_arraysize(map); ++i)
                if (map[i].button == e->button) {
                    if (e->down) sp_host_joy[n] |= map[i].bit;
                    else sp_host_joy[n] &= (uint8_t)~map[i].bit;
                }
}

static void mouse_move(float dx, float dy)
{
    mouse_x += dx;
    mouse_y -= dy;                  /* the port counts up when the mouse moves up */
    sp_host_mouse_x = (uint8_t)(int)SDL_floorf(mouse_x);
    sp_host_mouse_y = (uint8_t)(int)SDL_floorf(mouse_y);
}

static void mouse_button(int button, bool down)
{
    uint8_t bit = button == SDL_BUTTON_LEFT ? 2 : button == SDL_BUTTON_RIGHT ? 1 : 4;

    if (down) sp_host_mouse_buttons |= bit;
    else sp_host_mouse_buttons &= (uint8_t)~bit;
}

static void events(void)
{
    SDL_Event e;
    int n;

    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
            exit(0);
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat)
                break;
            if (e.key.key == SDLK_F11) {
                SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                break;
            }
            key_event(e.key.key, e.key.scancode, e.key.mod, true);
            break;
        case SDL_EVENT_KEY_UP:
            key_event(e.key.key, e.key.scancode, e.key.mod, false);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:       /* the key-up events go to another window */
            memset(held_by, 0, sizeof held_by);
            memset(sp_host_key_rows, 0, sizeof sp_host_key_rows);
            sp_host_key = 0;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            SDL_ConvertEventToRenderCoordinates(renderer, &e);
            mouse_move(e.motion.xrel / 2, e.motion.yrel / 2);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouse_button(e.button.button, e.button.down);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            for (n = 0; n < 2 && pads[n]; ++n) { }
            if (n < 2)
                pads[n] = SDL_OpenGamepad(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            for (n = 0; n < 2; ++n)
                if (pads[n] && SDL_GetGamepadID(pads[n]) == e.gdevice.which) {
                    SDL_CloseGamepad(pads[n]);
                    pads[n] = NULL;
                    sp_host_joy[n] = 0;
                }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            pad_event(&e.gbutton);
            break;
        }
    }
}

/* ------------------------------------------------------------ runs without a window */

/* SP_DESKTOP_KEYS: "FRAME NAME FRAMES" for a key or for button1 or button2,
 * "FRAME move DX DY" for the mouse, with commas between them. */
static void script_events(long frame)
{
    char name[32];
    long at, a, b;
    const char *p;
    int fields, button;
    SDL_Keycode key;
    bool down;

    for (p = script; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
        b = 0;
        fields = SDL_sscanf(p, "%ld %31[^ ,] %ld %ld", &at, name, &a, &b);
        if (fields < 3) {
            SDL_Log("SP_DESKTOP_KEYS: cannot read \"%s\"", p);
            exit(1);
        }
        if (!strcmp(name, "move")) {
            if (frame == at)
                mouse_move((float)a, (float)b);
            continue;
        }
        if (frame != at && frame != at + a)
            continue;
        down = frame == at;
        if (!strncmp(name, "button", 6)) {
            button = name[6] == '1' ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
            mouse_button(button, down);
            continue;
        }
        key = SDL_GetKeyFromName(name);
        if (key == SDLK_UNKNOWN) {
            SDL_Log("SP_DESKTOP_KEYS: no key is named \"%s\"", name);
            exit(1);
        }
        key_event(key, SDL_GetScancodeFromKey(key, NULL), SDL_KMOD_NONE, down);
    }
}

static void wav_header(void)
{
    SDL_SeekIO(wav, 0, SDL_IO_SEEK_SET);
    SDL_WriteIO(wav, "RIFF", 4);
    SDL_WriteU32LE(wav, 36 + wav_bytes);
    SDL_WriteIO(wav, "WAVEfmt ", 8);
    SDL_WriteU32LE(wav, 16);
    SDL_WriteU16LE(wav, 1);
    SDL_WriteU16LE(wav, 2);
    SDL_WriteU32LE(wav, SP_HOST_RATE);
    SDL_WriteU32LE(wav, SP_HOST_RATE * 4);
    SDL_WriteU16LE(wav, 4);
    SDL_WriteU16LE(wav, 16);
    SDL_WriteIO(wav, "data", 4);
    SDL_WriteU32LE(wav, wav_bytes);
}

/* The last frame: the picture, with each row doubled to its shape on a display. */
static void finish(void)
{
    const char *path = getenv("SP_DESKTOP_SHOT");
    SDL_Surface *small, *big;

    if (path) {
        sp_host_draw(pixels);
        small = SDL_CreateSurfaceFrom(SP_HOST_WIDTH, SP_HOST_HEIGHT, SDL_PIXELFORMAT_ARGB8888, pixels,
                                      SP_HOST_WIDTH * 4);
        big = small ? SDL_ScaleSurface(small, SP_HOST_WIDTH, SP_HOST_HEIGHT * 2, SDL_SCALEMODE_NEAREST) : NULL;
        if (!big || !SDL_SaveBMP(big, path))
            fail(path);
    }
    if (wav) {
        wav_header();
        SDL_CloseIO(wav);
    }
    exit(0);
}

/* ------------------------------------------------------------ each frame */

static void show_frame(int hz)
{
    static float sound[SP_HOST_RATE / 50 * 2];
    static Uint64 due;
    static long frame;
    int samples = SP_HOST_RATE / hz, i;
    Uint64 now;

    ++frame;
    sp_host_ay_render(sound, samples);
    if (stop_frame) {
        if (wav)
            for (i = 0; i < samples * 2; ++i) {
                SDL_WriteS16LE(wav, (Sint16)(SDL_clamp(sound[i], -1.0f, 1.0f) * 32767));
                wav_bytes += 2;
            }
        if (frame >= stop_frame)
            finish();
        script_events(frame);
        return;
    }
    if (audio && SDL_GetAudioStreamQueued(audio) < (int)sizeof sound * 4)
        SDL_PutAudioStreamData(audio, sound, samples * 2 * (int)sizeof(float));
    sp_host_draw(pixels);
    SDL_UpdateTexture(texture, NULL, pixels, SP_HOST_WIDTH * 4);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    events();
    now = SDL_GetTicksNS();
    due += SDL_NS_PER_SECOND / hz;
    if (due + SDL_NS_PER_SECOND / 10 < now)     /* too far behind to catch up */
        due = now;
    if (due > now)
        SDL_DelayPrecise(due - now);
}

/* The program's thread: called at line 192 of each frame. */
void sp_host_window_frame(void)
{
    SDL_SignalSemaphore(frame_ready);
    SDL_WaitSemaphore(frame_shown);
}

void sp_host_stop(void)
{
    for (;;)
        SDL_Delay(1000);
}

static void on_signal(int number)
{
    (void)number;
    sp_host_interrupt();
}

static int program_thread(void *unused)
{
    (void)unused;
    program = pthread_self();
    SDL_SignalSemaphore(started);           /* program is set */
    sp_program_main();
    SDL_SetAtomicInt(&ended, 1);
    SDL_SignalSemaphore(frame_ready);
    return 0;
}

static void run_frames(void)
{
    struct sigaction action;
    bool came;
    int hz;

    memset(&action, 0, sizeof action);
    action.sa_handler = on_signal;
    action.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &action, NULL);
    SDL_WaitSemaphore(started);
    for (;;) {
        hz = (sp_host_nr[0x05] & 4) ? 60 : 50;
        came = SDL_WaitSemaphoreTimeout(frame_ready, stop_frame ? LATE_MS : 1000 / hz);
        if (SDL_GetAtomicInt(&ended))
            return;
        if (!came)
            sp_host_late_frame();
        show_frame(hz);
        if (came)
            SDL_SignalSemaphore(frame_shown);
        else
            pthread_kill(program, SIGUSR1);
    }
}

/* ------------------------------------------------------------ start */

/* Characters 32 to 127, from SDL's debug font: the Spectrum's own is in its ROM. */
static void make_font(void)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *draw = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    char text[2] = { 0, 0 };
    int c, x, y;
    Uint32 *row;

    if (!draw)
        fail("font");
    for (c = 33; c < 127; ++c) {
        text[0] = (char)c;
        SDL_SetRenderDrawColor(draw, 0, 0, 0, 255);
        SDL_RenderClear(draw);
        SDL_SetRenderDrawColor(draw, 255, 255, 255, 255);
        SDL_RenderDebugText(draw, 0, 0, text);
        SDL_RenderPresent(draw);
        for (y = 0; y < 8; ++y) {
            row = (Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
            for (x = 0; x < 8; ++x)
                if (row[x] & 0xFF)
                    sp_host_font[(c - 32) * 8 + y] |= (uint8_t)(0x80 >> x);
        }
    }
    SDL_DestroyRenderer(draw);
    SDL_DestroySurface(surface);
}

int main(int argc, char **argv)
{
    const char *frames = getenv("SP_DESKTOP_FRAMES"), *path = getenv("SP_DESKTOP_WAV");
    SDL_AudioSpec spec = { SDL_AUDIO_F32, 2, SP_HOST_RATE };
    SDL_PropertiesID props;
    char *data;

    (void)argc;
    SDL_asprintf(&data, "%s.data", argv[0]);
    sp_host_data_open(data);
    SDL_free(data);
    make_font();
    sp_host_reset();
    sp_host_assets();
    if (frames) {
        stop_frame = strtol(frames, NULL, 10);
        if (stop_frame < 1) {
            SDL_Log("SP_DESKTOP_FRAMES is a number of frames, 1 or more, not \"%s\"", frames);
            return 1;
        }
        script = getenv("SP_DESKTOP_KEYS");
        if (path) {
            wav = SDL_IOFromFile(path, "wb");
            if (!wav)
                fail(path);
            wav_header();
        }
    } else {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            fail("SDL");
        if (!SDL_CreateWindowAndRenderer(SP_HOST_TITLE, SP_HOST_WIDTH * 3 / 2, SP_HOST_HEIGHT * 3,
                                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer))
            fail("window");
        SDL_SetRenderLogicalPresentation(renderer, SP_HOST_WIDTH, SP_HOST_HEIGHT * 2,
                                         SDL_LOGICAL_PRESENTATION_LETTERBOX);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                    SP_HOST_WIDTH, SP_HOST_HEIGHT);
        if (!texture)
            fail("texture");
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
        SDL_HideCursor();
        if (SDL_InitSubSystem(SDL_INIT_AUDIO))
            audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (audio)
            SDL_ResumeAudioStreamDevice(audio);
        else
            SDL_Log("no sound: %s", SDL_GetError());
    }
    started = SDL_CreateSemaphore(0);
    frame_ready = SDL_CreateSemaphore(0);
    frame_shown = SDL_CreateSemaphore(0);
    props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void *)program_thread);
    SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "program");
    SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, 8 * 1024 * 1024);
    if (!started || !frame_ready || !frame_shown || !SDL_CreateThreadWithProperties(props))
        fail("thread");
    run_frames();
    if (stop_frame)
        finish();
    return 0;
}
