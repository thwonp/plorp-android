package com.plorp.android;

import android.Manifest;
import android.app.ActivityManager;
import android.app.role.RoleManager;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.media.AudioManager;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Environment;
import android.os.Process;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.provider.Settings;
import android.util.Log;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.WindowManager;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

/** The Java half of native/include/pd_bridge.h. Called from any thread. */
final class Bridge {
    private static final String TAG = "plorp";
    private static volatile MainActivity act;
    private static Context ctx;
    private static volatile int battery = -1, home;
    private static volatile boolean charging;

    static native void nativeInputOpen(String path, boolean video);
    static native boolean nativeKey(int code, boolean down);
    /** A character typed on a real keyboard. */
    static native void nativeText(int c);
    static native void nativeAxes(float lx, float ly, float rx, float ry, float hx, float hy, float lt, float rt);
    static native void nativePointer(boolean down, float x, float y);
    /** When the touch about to go to SDL happened: SDL stamps it with when it came. */
    static native void nativeTouchTime(int ms);
    /** What: pd_touch.h's pd_finger (down, move, up, cancel). Pixels. */
    static native void nativeFinger(int what, int id, float x, float y, float side);
    static native void nativeRelease();
    static native boolean nativeGameFocus();
    static native boolean nativeVideoFocus();
    static native void nativeVideoFocusSet(boolean on);
    static native void nativeLogTo(String path, String line);

    static void init(MainActivity a) {
        act = a;
        if (ctx != null) return;
        ctx = a.getApplicationContext();
        BroadcastReceiver r = new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent i) { batteryRead(i); }
        };
        batteryRead(ctx.registerReceiver(r, new IntentFilter(Intent.ACTION_BATTERY_CHANGED)));
        AppsList.start(ctx);
    }

    private static void batteryRead(Intent i) {
        if (i == null) return;
        int l = i.getIntExtra(BatteryManager.EXTRA_LEVEL, -1), s = i.getIntExtra(BatteryManager.EXTRA_SCALE, 100);
        battery = l < 0 || s <= 0 ? -1 : l * 100 / s;
        charging = i.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0;
    }

    private static final String MODEL = Build.MODEL.replace('_', ' ');
    /** Anbernic's own Android on it. No sticks, but its pad declares two; a side key that sends F10. */
    static final boolean ROTATE = MODEL.equals("RG Rotate");
    private static final boolean ONE35 = MODEL.equals("MagicX One 35");

    /** Handhelds whose pad says B for the button labelled A. */
    static boolean faceSwapDefault() { return ONE35; }
    static boolean menuHoldIsHome() { return ROTATE || ONE35; }

    /** The Rotate's own keys, not a pad's on it. By name: its Android says its own pad is an external one. */
    static boolean rotateOwn(InputDevice d) {
        return ROTATE && (d == null || !d.isExternal() || d.getName().equals("retrogame_joypad"));
    }

    static boolean hasSticks() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null || rotateOwn(d)) continue;
            if (d.getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) != null) return true;
        }
        return false;
    }

    /** toggle or next, as a headset's button: musec.c's headset_keys reads it. */
    static void museKey(String act) {
        try { AppsList.write(new File(Paths.FILES, "run/tortos_btkey"), (act + " " + SystemClock.uptimeMillis() + "\n").getBytes(StandardCharsets.UTF_8)); }
        catch (IOException e) { Log.w(TAG, "muse key", e); }
    }

    static volatile boolean faceSwap = faceSwapDefault();
    static void setFaceSwap(boolean on) { faceSwap = on; }
    static void gameShow(boolean on) { act.link.show(on); }
    static boolean gameServiceStart() { return act.link.start(); }

    static boolean gameServiceUp() { return act.link.up(); }

    static boolean videoStart(String session) { return act.video.start(session); }
    static int videoPoll() { return act.video.poll(); }
    static boolean videoThere() { return act.video.there(); }
    static void videoStop() { act.video.stop(); }
    static void videoShow(boolean on) { act.video.show(on); }
    static int videoCap(int i) { return VideoCaps.get(i); }

    /** Test switches of a debug build: an empty file PD_FILES/run/debug-NAME. */
    static boolean debugSwitch(String name) {
        return (ctx.getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0 && new File(Paths.FILES, "run/debug-" + name).exists();
    }

    static boolean museServiceStart() {
        Wake.watch(ctx, "muse");
        if (debugSwitch("no-muse-start")) return true;
        return ctx.startService(new Intent().setComponent(new ComponentName(ctx, "com.plorp.android.muse.MuseService"))) != null;
    }

    static void appsRefresh() { AppsList.refresh(ctx); }
    static int appsGeneration() { return AppsList.generation.get(); }

    private static boolean open(Intent i) {
        try { act.startActivity(i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); return true; }
        catch (RuntimeException e) { Log.w(TAG, "cannot open " + i, e); return false; }
    }

    static boolean appLaunch(String c) {
        ComponentName n = ComponentName.unflattenFromString(c);
        return n != null && open(new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER).setComponent(n)
                .addFlags(Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED));
    }

    static boolean appInfo(String c) {
        ComponentName n = ComponentName.unflattenFromString(c);
        return n != null && open(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.fromParts("package", n.getPackageName(), null)));
    }

    /** pd_settings_page */
    static boolean openSettings(int page) {
        switch (page) {
            case 1: return open(new Intent(Settings.ACTION_WIFI_SETTINGS));
            case 2: return open(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS));
            case 3: return open(new Intent(Settings.ACTION_DISPLAY_SETTINGS));
            case 4: return open(new Intent(Settings.ACTION_SOUND_SETTINGS));
            case 5: homeAlias(true); return open(new Intent(Settings.ACTION_HOME_SETTINGS));
            case 6: return askFiles();
            default: return open(new Intent(Settings.ACTION_SETTINGS));
        }
    }

    /** HomeAlias makes us a choice in Android's list of home apps. On only from
     *  openSettings until a visit there ends without us being chosen. */
    static void homeAlias(boolean on) {
        ComponentName n = new ComponentName(ctx, "com.plorp.android.HomeAlias");
        int want = on ? PackageManager.COMPONENT_ENABLED_STATE_ENABLED : PackageManager.COMPONENT_ENABLED_STATE_DEFAULT;
        PackageManager pm = ctx.getPackageManager();
        if (pm.getComponentEnabledSetting(n) != want) pm.setComponentEnabledSetting(n, want, PackageManager.DONT_KILL_APP);
    }

    static boolean isHome() { return isHome(ctx); }
    static boolean isHome(Context c) {
        RoleManager r = c.getSystemService(RoleManager.class);
        return r != null && r.isRoleHeld(RoleManager.ROLE_HOME);
    }

    static void homePressed(int how) { home = how; }
    static synchronized int homeEvent() { int h = home; home = 0; return h; }

    static boolean hasFilesAccess() {
        return Build.VERSION.SDK_INT >= 30 ? Environment.isExternalStorageManager()
                : ctx.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    static boolean askFiles() {
        if (Build.VERSION.SDK_INT < 30) {
            act.requestPermissions(new String[] {Manifest.permission.READ_EXTERNAL_STORAGE, Manifest.permission.WRITE_EXTERNAL_STORAGE}, 9001);
            return true;
        }
        return open(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.fromParts("package", ctx.getPackageName(), null)))
                || open(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
    }

    static int updateCheck() { return Update.check(ctx); }
    static boolean updateAllowed() { return ctx.getPackageManager().canRequestPackageInstalls(); }
    static boolean updateOpen() { return Update.open(act); }
    static boolean updateIsOpen() { return Update.open; }

    /** Where the plorp folder may be, to PD_FILES/run/volumes.tsv: path, name. Internal storage first. Below Android 11
     *  an app cannot write to a card by its path. */
    static boolean volumes() {
        StringBuilder t = new StringBuilder("/storage/emulated/0\tInternal\n");
        StorageManager m = ctx.getSystemService(StorageManager.class);
        if (Build.VERSION.SDK_INT >= 30) {
            for (StorageVolume v : m.getStorageVolumes()) volume(t, v, v.getDirectory());
        } else {
            // Android 10 names no folder but ours on the card, and not every device lets an app write outside that one.
            for (File f : ctx.getExternalFilesDirs(null)) {
                int i = f == null ? -1 : f.getPath().indexOf("/Android/");
                File d = i < 0 ? null : new File(f.getPath().substring(0, i));
                StorageVolume v = d == null ? null : m.getStorageVolume(d);
                if (v != null && writable(d)) volume(t, v, d);
            }
        }
        try { AppsList.write(new File(Paths.FILES, "run/volumes.tsv"), t.toString().getBytes(StandardCharsets.UTF_8)); return true; }
        catch (IOException e) { Log.w(TAG, "volumes", e); return false; }
    }

    private static void volume(StringBuilder t, StorageVolume v, File d) {
        if (v.isPrimary() || d == null || !Environment.MEDIA_MOUNTED.equals(v.getState())) return;
        String name = v.getDescription(ctx).replaceAll("\\s+", " ");
        if (!name.contains("SD") && !name.contains("USB")) name = "SD Card (" + name + ")";    // the card's own label
        t.append(d.getPath()).append('\t').append(name).append('\n');
    }

    private static boolean writable(File d) {
        try { return File.createTempFile(".plorp", null, d).delete(); }
        catch (IOException e) { Log.i(TAG, "volumes: no writing to " + d); return false; }
    }

    /** Another plorp folder. Every process of ours has the old one: all of them start again. */
    static boolean folderSet(String path) {
        try { AppsList.write(Paths.CHOICE, path.getBytes(StandardCharsets.UTF_8)); }
        catch (IOException e) { Log.w(TAG, "folder", e); return false; }
        return leave(true);
    }

    /** Ends every process of ours, and starts them again if asked. The home app always starts again. */
    static boolean leave(boolean again) {
        ctx.stopService(new Intent().setComponent(new ComponentName(ctx, "com.plorp.android.muse.MuseService")));
        for (ActivityManager.RunningAppProcessInfo p : ctx.getSystemService(ActivityManager.class).getRunningAppProcesses())
            if (p.pid != Process.myPid()) Process.killProcess(p.pid);
        if (again || isHome()) act.startActivity(Intent.makeRestartActivityTask(new ComponentName(ctx, MainActivity.class)));
        else {
            act.finishAndRemoveTask();
            Process.killProcess(Process.myPid());
        }
        return true;
    }

    static int batteryPercent() { return battery; }
    static boolean batteryCharging() { return charging; }

    static boolean wifiConnected() {
        ConnectivityManager m = ctx.getSystemService(ConnectivityManager.class);
        for (Network n : m.getAllNetworks()) {
            NetworkCapabilities c = m.getNetworkCapabilities(n);
            if (c != null && c.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) return true;
        }
        return false;
    }

    static int volume(int max) {
        AudioManager m = ctx.getSystemService(AudioManager.class);
        return max != 0 ? m.getStreamMaxVolume(AudioManager.STREAM_MUSIC) : m.getStreamVolume(AudioManager.STREAM_MUSIC);
    }
    static void volumeSet(int level) {
        ctx.getSystemService(AudioManager.class).setStreamVolume(AudioManager.STREAM_MUSIC, level, 0);
    }

    static int brightness() {
        float b = act.getWindow().getAttributes().screenBrightness;
        return b < 0 ? -1 : Math.round(b * 100);
    }
    static void brightnessSet(int percent) {
        MainActivity a = act;
        a.runOnUiThread(() -> {
            WindowManager.LayoutParams p = a.getWindow().getAttributes();
            p.screenBrightness = percent < 0 ? WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE : Math.min(100, percent) / 100f;
            a.getWindow().setAttributes(p);
        });
    }

    static void keepScreenOn(boolean on) {
        MainActivity a = act;
        a.runOnUiThread(() -> {
            if (on) a.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            else a.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        });
    }

    static void rumble(int strength, int ms) {
        Vibrator v = ctx.getSystemService(Vibrator.class);
        if (v == null) return;
        if (strength <= 0 || ms <= 0) v.cancel();
        else v.vibrate(VibrationEffect.createOneShot(ms, Math.max(1, strength >> 8)));
    }

    @SuppressWarnings("deprecation")
    static float refreshHz() { return act.getWindowManager().getDefaultDisplay().getRefreshRate(); }
}
