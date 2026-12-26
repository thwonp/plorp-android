package com.plorp.android;

import android.app.ActivityManager;
import android.content.ContentProvider;
import android.content.ContentProviderClient;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.RemoteException;
import android.util.Log;

import java.util.function.BooleanSupplier;

/** A second way to start the :game, :muse and :video processes. The MagicX One35
 *  (MediaTek, Android 12) starts no service process of an app that was force-
 *  stopped, although the app runs again: bindService and startService say yes and
 *  nothing follows, until the next install. A provider's process it does start,
 *  and a process that is up gets its waiting services. */
public abstract class Wake extends ContentProvider {
    public static class Game extends Wake {}
    public static class Video extends Wake {}
    public static class Muse extends Wake {
        /** Also from inside the process: a start that got lost altogether is made again. */
        @Override public Bundle call(String m, String a, Bundle b) {
            Context c = getContext();
            c.startService(new Intent(c, com.plorp.android.muse.MuseService.class));
            return null;
        }
    }

    private static final int AFTER_MS = 300;      // a normal start takes about 100; asking for nothing does no harm

    /** Call after a bind or start of a service in process `name` ("game", "muse", "video"). */
    static void watch(Context c, String name) { watch(c, name, () -> true); }

    /** `wanted`: not, once what it was to do is over already. */
    static void watch(Context c, String name, BooleanSupplier wanted) {
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            if (!wanted.getAsBoolean() || up(c, name)) return;
            Log.w("plorp", ":" + name + " is not up after " + AFTER_MS + " ms; starting it through its provider");
            new Thread(() -> {
                // Unstable: with the usual kind Android ends this process too when that one dies soon after.
                try (ContentProviderClient p = c.getContentResolver().acquireUnstableContentProviderClient("com.plorp.android." + name)) {
                    if (p != null) p.call("wake", null, null);
                } catch (RemoteException | RuntimeException e) { Log.w("plorp", "wake " + name, e); }
                Log.w("plorp", ":" + name + (up(c, name) ? " is up now" : " is still not up"));
            }, "wake " + name).start();
        }, AFTER_MS);
    }

    static boolean up(Context c, String name) { return pid(c, name) != 0; }

    /** 0: there is none. */
    static int pid(Context c, String name) {
        for (ActivityManager.RunningAppProcessInfo p : c.getSystemService(ActivityManager.class).getRunningAppProcesses())
            if (p.processName.endsWith(":" + name)) return p.pid;
        return 0;
    }

    @Override public boolean onCreate() { return true; }
    @Override public Bundle call(String m, String a, Bundle b) { return null; }
    @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) { return null; }
    @Override public String getType(Uri u) { return null; }
    @Override public Uri insert(Uri u, ContentValues v) { return null; }
    @Override public int delete(Uri u, String s, String[] a) { return 0; }
    @Override public int update(Uri u, ContentValues v, String s, String[] a) { return 0; }
}
