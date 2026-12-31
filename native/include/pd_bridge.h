/* SPDX-License-Identifier: MIT */
/* What the launcher asks of Android. Implemented in native/bridge/pd_bridge.c
 * over JNI, by com.plorp.android.Bridge. Safe from any thread. */
#ifndef PD_BRIDGE_H
#define PD_BRIDGE_H
#include <stdbool.h>

/* The game surface over the menus (true) or under them (false), and the pad
 * with it (pd_input.focus). Call false on the render thread, right after
 * presenting the frame that must be seen: it waits for the GPU first. */
void pd_game_show(bool on);
bool pd_game_service_start(void);      /* bind :game; diatom.sock follows */
bool pd_game_service_up(void);         /* false: Android has not started :game's process (yet) */
bool pd_muse_service_start(void);      /* start :muse; muse.sock follows */

/* The video player: a process for one play (docs/architecture.md, "Video").
 * `session` is a file vidrun.h's vr_write made; vr_read reads the status file
 * it names, as when the player is a child. In order: pd_video_start,
 * pd_video_show(true), then each tick vr_read and pd_video_poll. The last
 * picture stays up after the end: pd_video_show(false) as pd_game_show(false).
 *
 * Shown it has the pad (a held one first after it was let go) and the screen
 * stays on: for Sleep When Paused, pd_keep_screen_on(false) while the status
 * says paused, and on again after. Not shown, or with the app in the
 * background, it is paused, and stays so when it is shown again. */
typedef enum { PD_VIDEO_NONE, PD_VIDEO_ON, PD_VIDEO_OVER } pd_video_state;
bool pd_video_start(const char *session);      /* false: one is on, or over and not polled yet */
/* rc, with OVER: the player's exit status, -1 it was killed or crashed, -2 it
 * never started, as vpl_result takes them. Said once. */
pd_video_state pd_video_poll(int *rc);
void pd_video_stop(void);              /* as Quit in its menu; ended after 3 s in any case */
void pd_video_show(bool on);
bool pd_video_menu_held(void);         /* Menu is down, and no other button */
bool pd_menu_pressed(void);            /* Menu went down since the last call, whoever has the pad */
bool pd_video_gone_back(bool swapped); /* B (swapped: A) was pressed since the start, with no player there yet to take it */
/* What the hardware decodes, for vidcaps.c: the tallest picture at 30 and at 60
 * frames and the most kbit/s; 0 none. Asked of Android once. */
typedef struct { int h, h60, kbps; } pd_video_codec;
typedef struct { pd_video_codec h264, hevc, hevc10; } pd_video_caps;
const pd_video_caps *pd_video_caps_get(void);

/* Installed apps. The list is PD_FILES/apps/apps.tsv: component, label, icon
 * PNG path, system app 0/1. pd_apps_generation changes when it does. */
void     pd_apps_refresh(void);
unsigned pd_apps_generation(void);
bool     pd_app_launch(const char *component);
bool     pd_app_info(const char *component);   /* Android's App info page */

/* The last Home press that reached us as the default home app, then cleared:
 * 0 none, 1 pressed while we were in front and no game had the pad, 2 pressed
 * in another app, which brought us to the front. Home during a game arrives as
 * a MENU tap instead. */
int  pd_home_event(void);

typedef enum { PD_SET_MAIN, PD_SET_WIFI, PD_SET_BLUETOOTH, PD_SET_DISPLAY,
               PD_SET_SOUND, PD_SET_HOME, PD_SET_FILES_ACCESS } pd_settings_page;
bool pd_open_settings(pd_settings_page page);
bool pd_is_home(void);                 /* the default home app is us */
bool pd_has_files_access(void);

/* Lists the storage there is in PD_FILES/run/volumes.tsv: path, name. */
bool pd_volumes(void);
/* Another plorp folder (P_CARD), and the app starts again: true is soon over. */
bool pd_folder_set(const char *path);
/* Ends the app, its music too, or starts it again: as the home app always the
 * second. True is soon over. */
bool pd_leave(bool restart);

/* An update of plorp (ota.h's OTA_APK, Update.java's FILE). Check: our package, a higher versionCode,
 * the key this plorp is signed with; the whole file is read. Open: Android's
 * installer, which asks the player to allow us first if need be; it is open until
 * the player is back here, the update cancelled, or it has ended us. */
typedef enum { PD_UPDATE_OK, PD_UPDATE_DAMAGED, PD_UPDATE_OTHER, PD_UPDATE_KEY } pd_update;
pd_update pd_update_check(void);
bool pd_update_allowed(void);          /* the player lets us install apps */
bool pd_update_open(void);
bool pd_update_is_open(void);

/* The next character typed on a real keyboard, ASCII; 0: none. */
int  pd_text_take(void);

/* A gesture over a game (pd_touch.h's pd_touch: 1 three-finger tap, 2 pinch),
 * then cleared; the fd is readable while there is one. */
int  pd_touch_take(void);
int  pd_touch_fd(void);

/* A pad whose keys go by the Xbox places (right is B) while its labels do not
 * (right is A): A and B, X and Y change places, in the menus and in games. The
 * default: a handheld known to be one. */
bool pd_face_swap_default(void);
void pd_face_swap(bool on);

/* A pad there has a stick: it declares one, and is not the built-in pad of a
 * handheld known to declare sticks it does not have. */
bool pd_has_sticks(void);
/* A handheld whose Menu button is Android's Back and, held, its Home: no app
 * sees the hold. Start, then Select, held is the way there. */
bool pd_menu_hold_is_home(void);

/* When the finger event being given to SDL happened, ms; on that thread only. */
unsigned pd_touch_time(void);

int  pd_battery_percent(void);         /* -1 unknown */
bool pd_battery_charging(void);
bool pd_wifi_connected(void);
int  pd_volume_get(int *max);          /* media stream */
void pd_volume_set(int level);
int  pd_brightness_get(void);          /* 0-100, this window's */
void pd_brightness_set(int percent);
void pd_keep_screen_on(bool on);
void pd_rumble(unsigned strength, unsigned ms);  /* 0-65535 */
float pd_refresh_hz(void);
#endif
