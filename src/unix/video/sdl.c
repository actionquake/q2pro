/*
Copyright (C) 2013 Andrey Nazarov

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program; if not, write to the Free Software Foundation, Inc.,
51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

//
// video.c
//

#include "shared/shared.h"
#include "common/cvar.h"
#include "common/common.h"
#include "common/files.h"
#include "common/zone.h"
#include "client/client.h"
#include "client/input.h"
#include "client/keys.h"
#include "client/ui.h"
#include "client/video.h"
#include "refresh/refresh.h"
#include "system/system.h"
#include "../res/q2pro.xbm"
#include <SDL.h>

static struct {
    SDL_Window      *window;
    SDL_GLContext   *context;
    vidFlags_t      flags;

    int             width;
    int             height;
    int             win_width;
    int             win_height;

    bool            wayland;
    int             focus_hack;
} sdl;

/*
===============================================================================

OPENGL STUFF

===============================================================================
*/

static void set_gl_attributes(void)
{
    r_opengl_config_t cfg = R_GetGLConfig();

    int colorbits = cfg.colorbits > 16 ? 8 : 5;
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, colorbits);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, colorbits);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, colorbits);

    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, cfg.depthbits);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, cfg.stencilbits);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    if (cfg.multisamples) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, cfg.multisamples);
    }

    if (cfg.debug)
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);

    if (cfg.profile) {
        if (cfg.profile == QGL_PROFILE_ES)
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        else
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, cfg.major_ver);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, cfg.minor_ver);
    }
}

static void *get_proc_addr(const char *sym)
{
    return SDL_GL_GetProcAddress(sym);
}

#ifdef __APPLE__
static void check_egl_resize(void);
#endif

static void swap_buffers(void)
{
    SDL_GL_SwapWindow(sdl.window);
#ifdef __APPLE__
    check_egl_resize();
#endif
}

static void swap_interval(int val)
{
    if (SDL_GL_SetSwapInterval(val) < 0)
        Com_EPrintf("Couldn't set swap interval %d: %s\n", val, SDL_GetError());
}

/*
===============================================================================

VIDEO

===============================================================================
*/

#ifdef __APPLE__
#include <dlfcn.h>
#include <pthread.h>
#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <unistd.h>

#define Q_EGL_WIDTH     0x3057
#define Q_EGL_HEIGHT    0x3056
#define Q_EGL_DRAW      0x3059

static bool preload_dylib(const char *dir, const char *name)
{
    char path[1024];

    if (Q_snprintf(path, sizeof(path), "%s/%s", dir, name) >= sizeof(path))
        return false;
    return dlopen(path, RTLD_LAZY | RTLD_GLOBAL) != NULL;
}

// libEGL, when the bootstrap loaded ANGLE
static void *angle_egl;

// ANGLE (OpenGL ES 3.0 on Metal) is used when the player picks an ES
// gl_profile and the ANGLE dylibs are bundled, in the .app's Frameworks
// folder or next to the executable. SDL gets them by absolute path, since
// the .app launcher changes the working directory, and ANGLE is pointed at
// Metal. Variables already set in the environment win.
static void macos_angle_bootstrap(void)
{
    static const char *const subdirs[] = { "/../Frameworks", "" };
    char exe[1024], egl[1100], gles[1100], ver[32];
    uint32_t size = sizeof(exe);
    size_t len = sizeof(ver);
    char *slash;
    int i;

    if (_NSGetExecutablePath(exe, &size) != 0)
        return;
    slash = strrchr(exe, '/');
    if (!slash)
        return;
    *slash = 0;

    // best effort for the OpenAL backend, loaded by leaf name too
    preload_dylib(exe, "libopenal.1.dylib");

    if (Q_strncasecmp(Cvar_VariableString("gl_profile"), "es", 2))
        return;

    // the bundled ANGLE build needs macOS 11
    if (sysctlbyname("kern.osproductversion", ver, &len, NULL, 0) || atoi(ver) < 11) {
        Com_WPrintf("ANGLE needs macOS 11 or later.\n");
        return;
    }

    for (i = 0; i < q_countof(subdirs); i++) {
        Q_snprintf(egl, sizeof(egl), "%s%s/libEGL.dylib", exe, subdirs[i]);
        Q_snprintf(gles, sizeof(gles), "%s%s/libGLESv2.dylib", exe, subdirs[i]);
        if (access(egl, R_OK) || access(gles, R_OK))
            continue;
        angle_egl = dlopen(egl, RTLD_LAZY | RTLD_GLOBAL);
        if (angle_egl && dlopen(gles, RTLD_LAZY | RTLD_GLOBAL))
            break;
        Com_EPrintf("Couldn't load ANGLE: %s\n", dlerror());
        return;
    }
    if (i == q_countof(subdirs)) {
        Com_WPrintf("ANGLE dylibs not found; using the system OpenGL ES, if any.\n");
        return;
    }

    setenv("SDL_VIDEO_EGL_DRIVER", egl, 0);
    setenv("SDL_VIDEO_GL_DRIVER", gles, 0);
    setenv("SDL_OPENGL_ES_DRIVER", "1", 0);
    setenv("ANGLE_DEFAULT_PLATFORM", "metal", 0);
    char *dir = realpath(egl, NULL);
    if (dir && (slash = strrchr(dir, '/')))
        *slash = 0;
    Com_Printf("Using ANGLE from %s.\n", dir ? dir : egl);
    free(dir);
}

static void *(*qeglGetCurrentDisplay)(void);
static void *(*qeglGetCurrentSurface)(int);
static unsigned (*qeglQuerySurface)(void *, void *, int, int *);

// SDL's Cocoa EGL path reports the window's logical size, but ANGLE
// backs the surface with a Metal layer at native (Retina) scale.
// Query the real surface size from EGL; no-op for desktop GL contexts.
// libEGL may not be loaded on the first call (desktop GL fallback boot);
// keep retrying so a later vid_restart into an ES context still works.
static bool egl_query_size(int *width, int *height)
{
    if (!qeglQuerySurface) {
        void *egl = angle_egl ? angle_egl : dlopen("libEGL.dylib", RTLD_LAZY | RTLD_NOLOAD);
        if (!egl)
            return false;
        qeglGetCurrentDisplay = dlsym(egl, "eglGetCurrentDisplay");
        qeglGetCurrentSurface = dlsym(egl, "eglGetCurrentSurface");
        qeglQuerySurface = dlsym(egl, "eglQuerySurface");
    }
    if (!qeglGetCurrentDisplay || !qeglGetCurrentSurface || !qeglQuerySurface)
        return false;

    void *dpy = qeglGetCurrentDisplay();
    void *surf = qeglGetCurrentSurface(Q_EGL_DRAW);
    int w = 0, h = 0;
    if (!dpy || !surf ||
        !qeglQuerySurface(dpy, surf, Q_EGL_WIDTH, &w) ||
        !qeglQuerySurface(dpy, surf, Q_EGL_HEIGHT, &h) ||
        w <= 0 || h <= 0)
        return false;

    *width = w;
    *height = h;
    return true;
}
#endif

static void mode_changed(void)
{
    SDL_GetWindowSize(sdl.window, &sdl.win_width, &sdl.win_height);

    SDL_GL_GetDrawableSize(sdl.window, &sdl.width, &sdl.height);

#ifdef __APPLE__
    egl_query_size(&sdl.width, &sdl.height);
#endif

    Uint32 flags = SDL_GetWindowFlags(sdl.window);
    if (flags & SDL_WINDOW_FULLSCREEN)
        sdl.flags |= QVF_FULLSCREEN;
    else
        sdl.flags &= ~QVF_FULLSCREEN;

    R_ModeChanged(sdl.width, sdl.height, sdl.flags);
    SCR_ModeChanged();
}

#ifdef __APPLE__
// surface size seen by the render thread (r_thread), for the main thread
static int egl_pending_w, egl_pending_h;
static int egl_pending;

// ANGLE applies layer resizes at swap time, so a query made when the
// resize event arrives can still return the previous size. Re-check
// after every swap and re-sync when the surface actually changed.
// With the render thread swapping, the re-sync (client code) is handed
// to the main thread, along with the size: the main thread may not hold
// the context, so it can't query the surface itself.
static void check_egl_resize(void)
{
    int w, h;

    if (!qeglQuerySurface)
        return; // never resolved: not an EGL context
    if (!egl_query_size(&w, &h) || (w == sdl.width && h == sdl.height))
        return;

    if (pthread_main_np()) {
        mode_changed();
        return;
    }

    egl_pending_w = w;
    egl_pending_h = h;
    __atomic_store_n(&egl_pending, 1, __ATOMIC_RELEASE);
}

static void apply_egl_resize(void)
{
    if (!__atomic_exchange_n(&egl_pending, 0, __ATOMIC_ACQUIRE))
        return;

    mode_changed();
    if (sdl.width != egl_pending_w || sdl.height != egl_pending_h) {
        sdl.width = egl_pending_w;
        sdl.height = egl_pending_h;
        R_ModeChanged(sdl.width, sdl.height, sdl.flags);
        SCR_ModeChanged();
    }
}
#endif

static void set_mode(void)
{
    Uint32 flags;
    vrect_t rc;
    int freq;

    if (vid_fullscreen->integer) {
        if (VID_GetFullscreen(&rc, &freq, NULL)) {
            SDL_DisplayMode mode = {
                .format         = SDL_PIXELFORMAT_UNKNOWN,
                .w              = rc.width,
                .h              = rc.height,
                .refresh_rate   = freq,
                .driverdata     = NULL
            };
            SDL_SetWindowDisplayMode(sdl.window, &mode);
            flags = SDL_WINDOW_FULLSCREEN;
        } else {
            flags = SDL_WINDOW_FULLSCREEN_DESKTOP;
        }
    } else {
        if (VID_GetGeometry(&rc)) {
            SDL_SetWindowSize(sdl.window, rc.width, rc.height);
            SDL_SetWindowPosition(sdl.window, rc.x, rc.y);
        }
        flags = 0;
    }

    SDL_SetWindowFullscreen(sdl.window, flags);
    mode_changed();
}

static void fatal_shutdown(void)
{
    SDL_SetWindowGrab(sdl.window, SDL_FALSE);
    SDL_SetRelativeMouseMode(SDL_FALSE);
    SDL_ShowCursor(SDL_ENABLE);
    SDL_Quit();
}

static char *get_clipboard_data(void)
{
    // returned data must be Z_Free'd
    char *text = SDL_GetClipboardText();
    char *copy = Z_CopyString(text);
    SDL_free(text);
    return copy;
}

static void set_clipboard_data(const char *data)
{
    SDL_SetClipboardText(data);
}

static void update_gamma(const byte *table)
{
    Uint16 ramp[256];
    int i;

    if (sdl.flags & QVF_GAMMARAMP) {
        for (i = 0; i < 256; i++) {
            ramp[i] = table[i] << 8;
        }
        SDL_SetWindowGammaRamp(sdl.window, ramp, ramp, ramp);
    }
}

static int my_event_filter(void *userdata, SDL_Event *event)
{
    // SDL uses relative time, we need absolute
    event->common.timestamp = Sys_Milliseconds();
    return 1;
}

static char *get_mode_list(void)
{
    SDL_DisplayMode mode;
    size_t size, len;
    char *buf;
    int i, num_modes;

    num_modes = SDL_GetNumDisplayModes(0);
    if (num_modes < 1)
        return Z_CopyString(VID_MODELIST);

    size = 8 + num_modes * 32 + 1;
    buf = Z_Malloc(size);

    len = Q_strlcpy(buf, "desktop ", size);
    for (i = 0; i < num_modes; i++) {
        if (SDL_GetDisplayMode(0, i, &mode) < 0)
            break;
        if (mode.refresh_rate == 0)
            continue;
        len += Q_scnprintf(buf + len, size - len, "%dx%d@%d ",
                           mode.w, mode.h, mode.refresh_rate);
    }
    buf[len - 1] = 0;

    return buf;
}

static int get_dpi_scale(void)
{
    if (sdl.win_width && sdl.win_height) {
        int scale_x = (sdl.width + sdl.win_width / 2) / sdl.win_width;
        int scale_y = (sdl.height + sdl.win_height / 2) / sdl.win_height;
        if (scale_x == scale_y)
            return Q_clip(scale_x, 1, 10);
    }

    return 1;
}

static void shutdown(void)
{
    if (sdl.context)
        SDL_GL_DeleteContext(sdl.context);

    if (sdl.window)
        SDL_DestroyWindow(sdl.window);

    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    memset(&sdl, 0, sizeof(sdl));
}

static bool create_window_and_context(const vrect_t *rc)
{
    sdl.window = SDL_CreateWindow(PRODUCT, rc->x, rc->y, rc->width, rc->height,
                                  SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!sdl.window) {
        Com_EPrintf("Couldn't create SDL window: %s\n", SDL_GetError());
        return false;
    }

    sdl.context = SDL_GL_CreateContext(sdl.window);
    if (!sdl.context) {
        Com_EPrintf("Couldn't create OpenGL context: %s\n", SDL_GetError());
        SDL_DestroyWindow(sdl.window);
        sdl.window = NULL;
        return false;
    }

    return true;
}

static bool init(void)
{
    vrect_t rc;

#ifdef __APPLE__
    macos_angle_bootstrap();
#endif

    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == -1) {
        Com_EPrintf("Couldn't initialize SDL video: %s\n", SDL_GetError());
        return false;
    }

    set_gl_attributes();

    SDL_SetEventFilter(my_event_filter, NULL);

    if (!VID_GetGeometry(&rc)) {
        rc.x = SDL_WINDOWPOS_UNDEFINED;
        rc.y = SDL_WINDOWPOS_UNDEFINED;
    }

    if (!create_window_and_context(&rc)) {
        Com_Printf("Falling back to failsafe config\n");
        SDL_GL_ResetAttributes();
        if (!create_window_and_context(&rc)) {
            shutdown();
            return false;
        }
    }

    SDL_SetWindowMinimumSize(sdl.window, 320, 240);

    SDL_StartTextInput();

    SDL_Surface *icon = SDL_CreateRGBSurfaceWithFormatFrom(q2icon_bits, q2icon_width, q2icon_height,
                                                           1, q2icon_width / 8, SDL_PIXELFORMAT_INDEX1LSB);
    if (icon) {
        SDL_Color colors[2] = {
            { 255, 255, 255 },
            {   0, 128, 128 }
        };
        SDL_SetPaletteColors(icon->format->palette, colors, 0, 2);
        SDL_SetColorKey(icon, SDL_TRUE, 0);
        SDL_SetWindowIcon(sdl.window, icon);
        SDL_FreeSurface(icon);
    }

    cvar_t *vid_hwgamma = Cvar_Get("vid_hwgamma", "0", CVAR_REFRESH);
    if (vid_hwgamma->integer) {
        Uint16  gamma[3][256];

        if (SDL_GetWindowGammaRamp(sdl.window, gamma[0], gamma[1], gamma[2]) == 0 &&
            SDL_SetWindowGammaRamp(sdl.window, gamma[0], gamma[1], gamma[2]) == 0) {
            Com_Printf("...enabling hardware gamma\n");
            sdl.flags |= QVF_GAMMARAMP;
        } else {
            Com_Printf("...hardware gamma not supported\n");
            Cvar_Reset(vid_hwgamma);
        }
    }

    Com_Printf("Using SDL video driver: %s\n", SDL_GetCurrentVideoDriver());

    // activate disgusting wayland hacks
    sdl.wayland = !strcmp(SDL_GetCurrentVideoDriver(), "wayland");

    return true;
}

/*
==========================================================================

EVENTS

==========================================================================
*/

static void window_event(SDL_WindowEvent *event)
{
    Uint32 flags = SDL_GetWindowFlags(sdl.window);
    active_t active;
    vrect_t rc;

    // wayland doesn't set SDL_WINDOW_*_FOCUS flags
    if (sdl.wayland) {
        switch (event->event) {
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            sdl.focus_hack = SDL_WINDOW_INPUT_FOCUS;
            break;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            sdl.focus_hack = 0;
            break;
        }
        flags |= sdl.focus_hack;
    }

    switch (event->event) {
    case SDL_WINDOWEVENT_MINIMIZED:
    case SDL_WINDOWEVENT_RESTORED:
    case SDL_WINDOWEVENT_ENTER:
    case SDL_WINDOWEVENT_LEAVE:
    case SDL_WINDOWEVENT_FOCUS_GAINED:
    case SDL_WINDOWEVENT_FOCUS_LOST:
    case SDL_WINDOWEVENT_SHOWN:
    case SDL_WINDOWEVENT_HIDDEN:
        if (flags & (SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_MOUSE_FOCUS)) {
            active = ACT_ACTIVATED;
        } else if (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) {
            active = ACT_MINIMIZED;
        } else {
            active = ACT_RESTORED;
        }
        CL_Activate(active);
        break;

    case SDL_WINDOWEVENT_MOVED:
        if (!(flags & SDL_WINDOW_FULLSCREEN)) {
            SDL_GetWindowSize(sdl.window, &rc.width, &rc.height);
            rc.x = event->data1;
            rc.y = event->data2;
            VID_SetGeometry(&rc);
        }
        break;

    case SDL_WINDOWEVENT_RESIZED:
        // only fires for external changes; SIZE_CHANGED below handles the resize itself
        if (!(flags & SDL_WINDOW_FULLSCREEN)) {
            SDL_GetWindowPosition(sdl.window, &rc.x, &rc.y);
            rc.width = event->data1;
            rc.height = event->data2;
            VID_SetGeometry(&rc);
        }
        break;

    case SDL_WINDOWEVENT_SIZE_CHANGED:
        // fires for every size change, including API-initiated and
        // fullscreen transitions that never send RESIZED
#if SDL_VERSION_ATLEAST(2, 0, 18)
    case SDL_WINDOWEVENT_DISPLAY_CHANGED:
        // moving to a display with a different backing scale changes the
        // drawable size without changing the window size
#endif
        mode_changed();
        break;
    }
}

static const byte scantokey[] = {
    #include "keytables/sdl.h"
};

static const byte scantokey2[] = {
    K_LCTRL, K_LSHIFT, K_LALT, K_LWINKEY, K_RCTRL, K_RSHIFT, K_RALT, K_RWINKEY
};

static void key_event(SDL_KeyboardEvent *event)
{
    unsigned key = event->keysym.scancode;

    if (key < q_countof(scantokey))
        key = scantokey[key];
    else if (key >= SDL_SCANCODE_LCTRL && key < SDL_SCANCODE_LCTRL + q_countof(scantokey2))
        key = scantokey2[key - SDL_SCANCODE_LCTRL];
    else
        key = 0;

    if (!key) {
        Com_DPrintf("%s: unknown scancode %d\n", __func__, event->keysym.scancode);
        return;
    }

    Key_Event2(key, event->state, event->timestamp);
}

static void text_event(const SDL_TextInputEvent *event)
{
    const byte *s = (const byte *)event->text;

#ifdef __APPLE__
    // Option types characters on macOS
    if (SDL_GetModState() & (KMOD_CTRL | KMOD_GUI))
        return;
#else
    if (SDL_GetModState() & (KMOD_CTRL | KMOD_LALT))
        return;
    // right Alt + letter shortcut, on layouts that have no AltGr
    if (SDL_GetModState() & KMOD_RALT && Q_isalpha(*s))
        return;
#endif

    while (*s) {
        if (*s < 128) {
            Key_CharEvent(*s++);
        } else if ((s[0] & 0xe0) == 0xc0 && (s[1] & 0xc0) == 0x80) {
            Key_CharEvent((s[0] & 0x1f) << 6 | (s[1] & 0x3f));
            s += 2;
        } else {
            s++;    // no use for anything above U+07FF
        }
    }
}

static void mouse_button_event(SDL_MouseButtonEvent *event)
{
    unsigned key;

    switch (event->button) {
    case SDL_BUTTON_LEFT:
        key = K_MOUSE1;
        break;
    case SDL_BUTTON_RIGHT:
        key = K_MOUSE2;
        break;
    case SDL_BUTTON_MIDDLE:
        key = K_MOUSE3;
        break;
    case SDL_BUTTON_X1:
        key = K_MOUSE4;
        break;
    case SDL_BUTTON_X2:
        key = K_MOUSE5;
        break;
    default:
        Com_DPrintf("%s: unknown button %d\n", __func__, event->button);
        return;
    }

    Key_Event(key, event->state, event->timestamp);
}

static void mouse_wheel_event(SDL_MouseWheelEvent *event)
{
    if (event->x > 0) {
        Key_Event(K_MWHEELRIGHT, true, event->timestamp);
        Key_Event(K_MWHEELRIGHT, false, event->timestamp);
    } else if (event->x < 0) {
        Key_Event(K_MWHEELLEFT, true, event->timestamp);
        Key_Event(K_MWHEELLEFT, false, event->timestamp);
    }

    if (event->y > 0) {
        Key_Event(K_MWHEELUP, true, event->timestamp);
        Key_Event(K_MWHEELUP, false, event->timestamp);
    } else if (event->y < 0) {
        Key_Event(K_MWHEELDOWN, true, event->timestamp);
        Key_Event(K_MWHEELDOWN, false, event->timestamp);
    }
}

static void pump_events(void)
{
    SDL_Event    event;

#ifdef __APPLE__
    apply_egl_resize();
#endif

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            Com_Quit(NULL, ERR_DISCONNECT);
            break;
        case SDL_WINDOWEVENT:
            window_event(&event.window);
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            key_event(&event.key);
            break;
        case SDL_TEXTINPUT:
            text_event(&event.text);
            break;
        case SDL_MOUSEMOTION:
            if (sdl.win_width && sdl.win_height)
                UI_MouseEvent(event.motion.x * sdl.width / sdl.win_width,
                              event.motion.y * sdl.height / sdl.win_height);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            mouse_button_event(&event.button);
            break;
        case SDL_MOUSEWHEEL:
            mouse_wheel_event(&event.wheel);
            break;
        }
    }
}

/*
===============================================================================

MOUSE

===============================================================================
*/

static bool get_mouse_motion(int *dx, int *dy)
{
    if (!SDL_GetRelativeMouseMode()) {
        return false;
    }
    SDL_GetRelativeMouseState(dx, dy);
    return true;
}

static void warp_mouse(int x, int y)
{
    SDL_WarpMouseInWindow(sdl.window, x, y);
    SDL_GetRelativeMouseState(NULL, NULL);
}

static void shutdown_mouse(void)
{
    SDL_SetWindowGrab(sdl.window, SDL_FALSE);
    SDL_SetRelativeMouseMode(SDL_FALSE);
    SDL_ShowCursor(SDL_ENABLE);
}

static bool init_mouse(void)
{
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        return false;
    }

    Com_Printf("SDL mouse initialized.\n");
    return true;
}

static void grab_mouse(bool grab)
{
    SDL_SetWindowGrab(sdl.window, grab);
    SDL_SetRelativeMouseMode(grab && !(Key_GetDest() & KEY_MENU));
    SDL_GetRelativeMouseState(NULL, NULL);
    SDL_ShowCursor(!(sdl.flags & QVF_FULLSCREEN));
}

static bool probe(void)
{
    return true;
}

const vid_driver_t vid_sdl = {
    .name = "sdl",
    .text_events = true,

    .probe = probe,
    .init = init,
    .shutdown = shutdown,
    .fatal_shutdown = fatal_shutdown,
    .pump_events = pump_events,

    .get_mode_list = get_mode_list,
    .get_dpi_scale = get_dpi_scale,
    .set_mode = set_mode,
    .update_gamma = update_gamma,

    .get_proc_addr = get_proc_addr,
    .swap_buffers = swap_buffers,
    .swap_interval = swap_interval,

    .get_clipboard_data = get_clipboard_data,
    .set_clipboard_data = set_clipboard_data,

    .init_mouse = init_mouse,
    .shutdown_mouse = shutdown_mouse,
    .grab_mouse = grab_mouse,
    .warp_mouse = warp_mouse,
    .get_mouse_motion = get_mouse_motion,
};
