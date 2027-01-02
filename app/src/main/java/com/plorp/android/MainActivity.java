package com.plorp.android;

import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.hardware.input.InputManager;
import android.media.AudioManager;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.os.Looper;
import android.os.Handler;
import android.os.Process;
import android.os.SystemClock;
import android.system.Os;
import android.util.Log;
import android.util.SparseIntArray;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

import java.util.Arrays;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLControllerManager;
import org.libsdl.app.SDLSurface;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;

/** The launcher (libmain.so, on SDL's thread), and everything the game needs
 *  from an activity: its surface (GameLink), the pad, the Home button. */
public class MainActivity extends SDLActivity {
    private static final String TAG = "plorp";
    private static MainActivity live;

    GameLink link;
    VideoLink video;
    private boolean stopped;

    @Override protected String[] getLibraries() {
        return new String[] {"SDL2", "SDL2_image", "SDL2_ttf", "main"};
    }

    @Override protected void onCreate(Bundle b) {
        if (live != null) {
            // A second instance: we became, or stopped being, the home app, and
            // Android keeps home in a task of its own. SDL lives once in a
            // process: drop the old one, and let Android start this one anew.
            live.finishAndRemoveTask();
            Process.killProcess(Process.myPid());
        }
        live = this;
        env();
        link = new GameLink(this);
        video = new VideoLink(this);
        super.onCreate(b);
        if (mBrokenLibraries) return;
        // A bug report comes after plorp was started again: keep the log before.
        new File(Paths.USERDATA + "/logs/launcher.log").renameTo(new File(Paths.USERDATA + "/logs/launcher.log.1"));
        Bridge.nativeLogTo(Paths.USERDATA + "/logs/launcher.log", Paths.BUILD);
        Log.i(TAG, Paths.BUILD);
        Bridge.nativeInputOpen(Paths.FILES + "/run/input.shm", false);
        Bridge.nativeInputOpen(Paths.FILES + "/run/video.shm", true);
        Bridge.init(this);
        // A pad that goes away with its stick held sends no centred position.
        getSystemService(InputManager.class).registerInputDeviceListener(new InputManager.InputDeviceListener() {
            @Override public void onInputDeviceAdded(int id) {}
            @Override public void onInputDeviceChanged(int id) {}
            @Override public void onInputDeviceRemoved(int id) { Bridge.nativeRelease(); }
        }, null);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            // Stick events at once, not gathered up until the next frame.
            getWindow().getDecorView().requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_JOYSTICK);
        } else unbuffered29();
        immersive();
    }

    private void env() {
        String f = Paths.FILES, res = Paths.RES, card = Paths.CARD, user = Paths.USERDATA;
        for (String d : new String[] {f + "/run", f + "/cores", f + "/apps", user + "/logs", f + "/userdata/shared"}) new File(d).mkdirs();
        String[] e = {
            "PD_FILES", f, "PD_CURL", getApplicationInfo().nativeLibraryDir + "/libcurlbin.so", "PD_CACERT", res + "/cacert.pem",
            "TORTOS_ROOT", res, "TORTOS_CORES", Paths.CORES, "TORTOS_CARD", card, "TORTOS_ROMS", card + "/Roms",
            "TORTOS_USERDATA", user, "TORTOS_SHARED", f + "/userdata/shared", "TORTOS_WEB", res + "/res/web",
            "TORTOS_FONT", res + "/menu.ttf", "HOME", user, "TMPDIR", f + "/run"};
        try {
            for (int i = 0; i < e.length; i += 2) Os.setenv(e[i], e[i + 1], true);
            // Lets the launcher take its core downloads from a test server.
            if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) Os.setenv("PD_DEBUGGABLE", "1", true);
            PackageInfo p = getPackageManager().getPackageInfo(getPackageName(), 0);
            if (p.lastUpdateTime != p.firstInstallTime) Os.setenv("PD_UPDATED", "1", true);
        }
        catch (android.system.ErrnoException | PackageManager.NameNotFoundException x) { throw new IllegalStateException(x); }
    }

    // ---- before the launcher starts ----

    /** On SDL's thread, just before main(). Files access is the launcher's to ask for. */
    @Override protected String[] getArguments() {
        try { unpack(); } catch (IOException e) { Log.e(TAG, "unpack", e); }
        return new String[0];
    }

    /** assets/res to PD_FILES/res after each install. Overwrites, never deletes:
     *  the player's own equalizer files live there too. The N64 core reads arqn64-shaders beside itself. */
    private void unpack() throws IOException {
        File stamp = new File(Paths.RES, ".stamp");
        String want;
        try { want = Long.toString(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime); }
        catch (PackageManager.NameNotFoundException e) { throw new IOException(e); }
        if (stamp.exists() && new String(Files.readAllBytes(stamp.toPath()), StandardCharsets.UTF_8).equals(want)) return;
        long t = SystemClock.elapsedRealtime();
        int n = 0;
        byte[] buf = new byte[1 << 16];
        try (BufferedReader r = new BufferedReader(new InputStreamReader(getAssets().open("res.index"), StandardCharsets.UTF_8))) {
            for (String p; (p = r.readLine()) != null; n++) {
                File out = new File(p.startsWith("arqn64-shaders/") ? Paths.CORES : Paths.RES, p), part = new File(out.getPath() + ".part");
                out.getParentFile().mkdirs();
                try (InputStream i = getAssets().open("res/" + p); OutputStream o = new FileOutputStream(part)) {
                    for (int k; (k = i.read(buf)) > 0; ) o.write(buf, 0, k);
                }
                if (!part.renameTo(out)) throw new IOException("rename " + out);
            }
        }
        AppsList.write(stamp, want.getBytes(StandardCharsets.UTF_8));
        Log.i(TAG, "unpacked " + n + " files in " + (SystemClock.elapsedRealtime() - t) + " ms");
    }

    // ---- lifecycle ----

    @Override protected void onStart() {
        super.onStart();
        if (link != null) { link.background(false); video.background(false); }
    }

    @Override protected void onStop() {
        // Android may kill us any time from here on: diatom pauses and saves.
        if (link != null) { link.background(true); video.background(true); }
        stopped = true;
        mMenuDown = false;
        super.onStop();
    }

    @Override protected void onResume() {
        super.onResume();
        stopped = false;
        if (mBrokenLibraries) return;
        if (!Bridge.isHome()) Bridge.homeAlias(false);
    }

    @Override protected void onActivityResult(int request, int result, Intent i) {
        super.onActivityResult(request, result, i);
        if (request == Update.REQUEST) Update.open = false;
    }

    @Override protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        if (!i.hasCategory(Intent.CATEGORY_HOME)) return;
        // Home out of a Menu button still held (Bridge.menuHoldIsHome), with us the home app: the hold goes on, as Menu's.
        if (mMenuDown) return;
        if (stopped) Bridge.homePressed(2);
        else if (below()) menuTap();
        else Bridge.homePressed(1);
    }

    // ---- the window ----

    @Override protected SDLSurface createSDLSurface(Context c) {
        SDLSurface s = super.createSDLSurface(c);
        s.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override public void surfaceCreated(SurfaceHolder h) {}
            @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int hgt) { link.attach(s, w, hgt); video.attach(s, w, hgt); sideEdges(w, hgt); }
            @Override public void surfaceDestroyed(SurfaceHolder h) {}
        });
        return s;
    }

    /** The manifest decides: landscape, by the sensor. */
    @Override public void setOrientationBis(int w, int h, boolean resizable, String hint) {}

    @SuppressWarnings("deprecation")
    private void immersive() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            if (c == null) return;
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override public void onWindowFocusChanged(boolean on) {
        super.onWindowFocusChanged(on);
        if (mBrokenLibraries) return;
        // Recents may be all we hear before a swipe there kills us (Android 13 on the Odin): diatom saves, the game plays on.
        link.focus(on);
        if (on) immersive();
        else Bridge.nativeRelease();
    }

    // ---- input: SDL for the launcher, the shared page for the game ----

    /** A pad's keys that are down, and what each was passed on as: it comes up as that, whatever the setting is by then. */
    private final SparseIntArray mFace = new SparseIntArray();

    private static int faceSwapped(int k) {
        switch (k) {
            case KeyEvent.KEYCODE_BUTTON_A: return KeyEvent.KEYCODE_BUTTON_B;
            case KeyEvent.KEYCODE_BUTTON_B: return KeyEvent.KEYCODE_BUTTON_A;
            case KeyEvent.KEYCODE_BUTTON_X: return KeyEvent.KEYCODE_BUTTON_Y;
            case KeyEvent.KEYCODE_BUTTON_Y: return KeyEvent.KEYCODE_BUTTON_X;
            default: return k;
        }
    }

    /** Swap A/B and X/Y, for the menus and the games alike. A key no device sent (adb's `input`) stays what it says. */
    private KeyEvent face(KeyEvent e) {
        int k = e.getKeyCode(), at = e.getDeviceId() << 10 | k, to;
        if (e.getDeviceId() <= 0 || faceSwapped(k) == k) return e;
        if (e.getAction() == KeyEvent.ACTION_DOWN) {
            to = e.getRepeatCount() > 0 ? mFace.get(at, k) : Bridge.faceSwap ? faceSwapped(k) : k;
            mFace.put(at, to);
        } else {
            to = mFace.get(at, k);
            mFace.delete(at);
        }
        return to == k ? e : new KeyEvent(e.getDownTime(), e.getEventTime(), e.getAction(), to, e.getRepeatCount(), e.getMetaState(),
                e.getDeviceId(), e.getScanCode(), e.getFlags(), e.getSource());
    }

    @Override public boolean dispatchKeyEvent(KeyEvent raw) {
        KeyEvent e = face(raw);
        int k = e.getKeyCode();
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        if (mBrokenLibraries) return super.dispatchKeyEvent(e);
        if (k == KeyEvent.KEYCODE_F10 && Bridge.rotateOwn(e.getDevice())) {
            if (e.getRepeatCount() == 0) sideKey(e);
            return true;
        }
        if (mediaKey(k)) { getSystemService(AudioManager.class).dispatchMediaKeyEvent(e); return true; }
        if (down) link.keyTime = e.getEventTime();
        if (k == KeyEvent.KEYCODE_BACK && (mNavBack || (e.getFlags() & KeyEvent.FLAG_VIRTUAL_HARD_KEY) != 0 && !below())) {
            // Android's own Back, a swipe from the side or its button: one step back on the shelf, as B. A game's or a video's is the menu.
            if (down && e.getRepeatCount() == 0) onNativeKeyDown(KeyEvent.KEYCODE_DEL);
            if (!down) onNativeKeyUp(KeyEvent.KEYCODE_DEL);
            mNavBack = down;
            return true;
        }
        if (k == KeyEvent.KEYCODE_BACK || k == KeyEvent.KEYCODE_BUTTON_MODE) { if (e.getRepeatCount() == 0) back(down); return true; }
        if (e.getRepeatCount() == 0) Bridge.nativeKey(k, down);
        if (down) Bridge.nativeText(e.getUnicodeChar());
        if (down && Bridge.nativeVideoFocus() && Bridge.debugSwitch("video")) return true;    // VideoTest: no launcher waits for the player
        boolean pad = KeyEvent.isGamepadButton(k) || (k >= KeyEvent.KEYCODE_DPAD_UP && k <= KeyEvent.KEYCODE_DPAD_RIGHT);
        if (pad && !SDLControllerManager.isDeviceSDLJoystick(e.getDeviceId())) {
            // From something that is no pad to SDL (adb's `input`): give it to the pad.
            int id = firstPad();
            if (id > 0 && (down ? SDLControllerManager.onNativePadDown(id, k) : SDLControllerManager.onNativePadUp(id, k)) == 0) return true;
        }
        return super.dispatchKeyEvent(e) || pad;
    }

    private boolean mNavBack;      // it went down as the shelf's, so it comes up there too

    /** The Rotate's side key is Muse+'s: a tap plays or pauses, two skip a track. A tap waits to see whether a second one
     *  comes. Held, it is the ROM's, which changes the home app and opens it: nothing of ours then. */
    private static final int SIDE_HOLD = 450, SIDE_DOUBLE = 250;
    private final Handler mSideKey = new Handler(Looper.getMainLooper());
    private boolean mSideDown, mSideTapped;

    private void sideKey(KeyEvent e) {
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        boolean tap = !down && mSideDown && !e.isCanceled() && e.getEventTime() - e.getDownTime() < SIDE_HOLD;
        mSideKey.removeCallbacksAndMessages(null);
        mSideDown = down;
        if (down) return;
        if (!tap) mSideTapped = false;
        else if (mSideTapped) { mSideTapped = false; Bridge.museKey("next"); }
        else {
            mSideTapped = true;
            mSideKey.postDelayed(() -> { mSideTapped = false; Bridge.museKey("toggle"); }, SIDE_DOUBLE);
        }
    }

    /** For the media session (Muse, or whatever plays): SDL would swallow them. */
    private static boolean mediaKey(int k) {
        switch (k) {
            case KeyEvent.KEYCODE_HEADSETHOOK: case KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE: case KeyEvent.KEYCODE_MEDIA_STOP:
            case KeyEvent.KEYCODE_MEDIA_NEXT: case KeyEvent.KEYCODE_MEDIA_PREVIOUS: case KeyEvent.KEYCODE_MEDIA_PLAY:
            case KeyEvent.KEYCODE_MEDIA_PAUSE: return true;
            default: return false;
        }
    }

    private static int firstPad() {
        for (int id : InputDevice.getDeviceIds()) if (id > 0 && SDLControllerManager.isDeviceSDLJoystick(id)) return id;
        return 0;
    }

    /** Back and Guide are MENU to a game and AC_BACK to SDL (which would hold a Guide release back for 250 ms). */
    private boolean mMenuDown;

    private void back(boolean down) {
        mMenuDown = down;
        Bridge.nativeKey(KeyEvent.KEYCODE_BACK, down);
        if (down) onNativeKeyDown(KeyEvent.KEYCODE_BACK); else onNativeKeyUp(KeyEvent.KEYCODE_BACK);
    }

    private void menuTap() { back(true); back(false); }

    @Override public void onBackPressed() { menuTap(); }

    private static float axis(MotionEvent e, int a, int b) {
        float x = e.getAxisValue(a);
        return x != 0 || b < 0 ? x : e.getAxisValue(b);
    }

    /** Android 10 has no request for the stick, only the switch behind the one for touch, which each lifted finger turns
     *  off: turned on again with every stick event. Found by reflection twice over, as Android 10 hides it from the plain kind. */
    private Field mUnbuffered;

    private void unbuffered29() {
        try {
            Method find = Class.class.getDeclaredMethod("getDeclaredField", String.class);
            mUnbuffered = (Field) find.invoke(Class.forName("android.view.ViewRootImpl"), "mUnbufferedInputDispatch");
            mUnbuffered.setAccessible(true);
        } catch (ReflectiveOperationException | RuntimeException x) { mUnbuffered = null; Log.w(TAG, "stick: buffered", x); }
    }

    private void unbuffer() {
        try { mUnbuffered.setBoolean(getWindow().getDecorView().getParent(), true); }
        catch (ReflectiveOperationException | RuntimeException x) { mUnbuffered = null; Log.w(TAG, "stick: buffered", x); }
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (mUnbuffered != null && e.isFromSource(InputDevice.SOURCE_JOYSTICK)) unbuffer();
        if (!mBrokenLibraries && e.isFromSource(InputDevice.SOURCE_JOYSTICK) && e.getAction() == MotionEvent.ACTION_MOVE)
            Bridge.nativeAxes(e.getAxisValue(MotionEvent.AXIS_X), e.getAxisValue(MotionEvent.AXIS_Y),
                    e.getAxisValue(MotionEvent.AXIS_Z), e.getAxisValue(MotionEvent.AXIS_RZ),
                    e.getAxisValue(MotionEvent.AXIS_HAT_X), e.getAxisValue(MotionEvent.AXIS_HAT_Y),
                    axis(e, MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE), axis(e, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS));
        return super.dispatchGenericMotionEvent(e);
    }

    /** The input is a game's or the video player's, not the launcher's. */
    private static boolean below() { return Bridge.nativeGameFocus() || Bridge.nativeVideoFocus(); }

    private boolean mFingers, mGameTouch;

    /** To the gestures of pd_touch.h: a three-finger tap and a pinch over a game or a video. */
    private void fingers(MotionEvent e, int a) {
        float side = Math.min(mLayout.getWidth(), mLayout.getHeight());
        int i = e.getActionIndex();
        if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_CANCEL) Bridge.nativeFinger(3, 0, 0, 0, side);
        if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) Bridge.nativeFinger(0, e.getPointerId(i), e.getX(i), e.getY(i), side);
        else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP) Bridge.nativeFinger(2, e.getPointerId(i), e.getX(i), e.getY(i), side);
        else if (a == MotionEvent.ACTION_MOVE)
            for (int p = 0; p < e.getPointerCount(); p++) Bridge.nativeFinger(1, e.getPointerId(p), e.getX(p), e.getY(p), side);
    }

    /** One finger is the game's (a DS's stylus), more are a gesture till all are up. It reaches the game POINTER_HOLD late, or
     *  the first finger of a gesture would press what is under it, at the place it came down, and stays POINTER_MIN at least:
     *  a game that looks once a frame would miss a shorter one. */
    private static final int POINTER_HOLD = 45, POINTER_MIN = 50, SIDE_SWIPE = 60;
    private final Handler mPointer = new Handler(Looper.getMainLooper());
    private boolean mHeldBack;
    private long mPressed;
    private float mX, mY;

    private void press(float x, float y) {
        mHeldBack = false;
        mPressed = SystemClock.uptimeMillis();
        if (below()) Bridge.nativePointer(true, x, y);
    }

    /** A finger that came down on a side edge over a game or a video: swiped in it is Menu, as Back is; else it is the game's after all. */
    private int mSide;
    private float mX0, mY0;

    private boolean side(MotionEvent e, int a) {
        float in = (e.getX() - mX0) * mSide, dy = Math.abs(e.getY() - mY0);
        if (a != MotionEvent.ACTION_MOVE || mFingers) { mSide = 0; return false; }
        if (in >= SIDE_SWIPE && in > dy) {
            mSide = 0;
            mFingers = true;           // nothing more of it for the game
            mHeldBack = false;
            menuTap();
        } else if (dy >= SIDE_SWIPE) {
            mSide = 0;
            press(mX, mY);
        }
        return true;
    }

    private void pointer(MotionEvent e, int a, boolean down) {
        mX = e.getX() / mLayout.getWidth();
        mY = e.getY() / mLayout.getHeight();
        if (mSide != 0 && side(e, a)) return;
        if (a == MotionEvent.ACTION_DOWN) {
            float x = mX, y = mY;
            mPointer.removeCallbacksAndMessages(null);
            Bridge.nativePointer(false, x, y);
            mHeldBack = true;
            mX0 = e.getX(); mY0 = e.getY();
            int edge = mLayout.getWidth() / 24;
            mSide = !below() ? 0 : mX0 < edge ? 1 : mX0 >= mLayout.getWidth() - edge ? -1 : 0;
            if (mSide != 0) return;
            mPointer.postDelayed(() -> press(x, y), POINTER_HOLD);
            // A finger that moved meanwhile and rests now sends nothing more.
            mPointer.postDelayed(() -> { if (below()) Bridge.nativePointer(true, mX, mY); }, POINTER_HOLD + 20);
        } else if (mFingers || a == MotionEvent.ACTION_CANCEL) {
            mPointer.removeCallbacksAndMessages(null);
            mHeldBack = false;
            boolean game = Bridge.nativeGameFocus();     // to the player a finger up is a tap: 0, 0 takes it back
            Bridge.nativePointer(false, game ? mX : 0, game ? mY : 0);
        } else if (down) {
            if (!mHeldBack && SystemClock.uptimeMillis() - mPressed >= 20) Bridge.nativePointer(true, mX, mY);
        } else {
            mPointer.removeCallbacksAndMessages(null);
            if (mHeldBack) press(mX, mY);
            long left = mPressed + POINTER_MIN - SystemClock.uptimeMillis();
            if (left <= 0) Bridge.nativePointer(false, mX, mY);
            else mPointer.postDelayed(() -> Bridge.nativePointer(false, mX, mY), left);
        }
    }

    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        if (mBrokenLibraries || mLayout.getWidth() == 0) return super.dispatchTouchEvent(e);
        int a = e.getActionMasked();
        boolean down = a != MotionEvent.ACTION_UP && a != MotionEvent.ACTION_CANCEL;
        if (a == MotionEvent.ACTION_DOWN) {
            mFingers = false; mGameTouch = below();
            // Each place as it comes. Gathered up until the next frame, Android guesses the last one ahead,
            // and a finger that then rests never sends the true one: a list, or a DS's stylus, stood past it.
            getWindow().getDecorView().requestUnbufferedDispatch(e);
        }
        if (e.getPointerCount() > 1) mFingers = true;
        // One that began on a menu is the menu's to its end, though the game is back by then.
        if (mGameTouch && below()) fingers(e, a);
        if (mGameTouch) pointer(e, a, down);
        // The end of a touch always reaches SDL: the game may have taken over in its middle.
        if (down && below()) return true;
        Bridge.nativeTouchTime((int) e.getEventTime());
        return super.dispatchTouchEvent(a == MotionEvent.ACTION_CANCEL ? cancelled(e) : e);
    }

    /** SDL makes finger-ups of a cancel, which would be a tap: touch.c knows these by a pressure below 0. */
    private static MotionEvent cancelled(MotionEvent e) {
        int n = e.getPointerCount();
        MotionEvent.PointerProperties[] id = new MotionEvent.PointerProperties[n];
        MotionEvent.PointerCoords[] at = new MotionEvent.PointerCoords[n];
        for (int i = 0; i < n; i++) {
            e.getPointerProperties(i, id[i] = new MotionEvent.PointerProperties());
            e.getPointerCoords(i, at[i] = new MotionEvent.PointerCoords());
            at[i].pressure = -1;
        }
        return MotionEvent.obtain(e.getDownTime(), e.getEventTime(), MotionEvent.ACTION_CANCEL, n, id, at, 0, 0, 1, 1, e.getDeviceId(), 0, e.getSource(), 0);
    }

    /** The side edges are ours, or Android's own Back would come on top of ours, and only at the second swipe while its bars are hidden. */
    private void sideEdges(int w, int h) {
        int b = w / 12;
        mLayout.setSystemGestureExclusionRects(Arrays.asList(new Rect(0, 0, b, h), new Rect(w - b, 0, w, h)));
    }
}
