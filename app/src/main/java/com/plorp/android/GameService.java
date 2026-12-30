package com.plorp.android;

import android.app.Service;
import android.content.Intent;
import android.os.IBinder;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import android.view.Surface;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

/** The :game process: the resident diatom. It ends itself after a game whose
 *  core cannot run twice in one process, and dies with a crashing core; the
 *  main process (GameLink) binds a new one either way. */
public class GameService extends Service {
    static { System.loadLibrary("diatom"); }

    private static native boolean nativeStart(String[] args, String[] dirs);
    private static native void nativeSurface(Surface s, int w, int h);
    private static native void nativeBackground(boolean on);
    private static native void nativeFocus(boolean on);
    private static native int nativeRumbleWait();

    private final IGame.Stub binder = new IGame.Stub() {
        @Override public void surface(Surface s, int w, int h) {
            nativeSurface(s, w, h);
            if (s != null) s.release();
        }
        @Override public void background(boolean on) { nativeBackground(on); }
        @Override public void focus(boolean on) { nativeFocus(on); }
    };

    private static boolean started;

    /** Again in the same process when only the main process died: diatom runs on. */
    @Override public void onCreate() {
        super.onCreate();
        if (started) return;
        started = true;
        String run = Paths.FILES + "/run", logs = Paths.USERDATA + "/logs";
        new File(run).mkdirs();
        new File(logs).mkdirs();
        try (FileOutputStream o = new FileOutputStream(logs + "/diatom.log", true)) {
            o.write((Paths.BUILD + "\n").getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) { Log.w("plorp", "diatom.log", e); }
        Pico8.prepare(getApplicationInfo().nativeLibraryDir);
        nativeStart(new String[] {"diatom", "--socket", run + "/diatom.sock", "--cores", Paths.FILES + "/cores",
                        "--system", Paths.CARD + "/Bios", "--save", Paths.CARD + "/Saves", "--host-menu"},
                new String[] {run + "/input.shm", logs + "/diatom.log", run, Paths.FILES + "/userdata"});
        Thread t = new Thread(this::rumbleLoop, "rumble");
        t.setDaemon(true);
        t.start();
    }

    private void rumbleLoop() {
        Vibrator v = getSystemService(Vibrator.class);
        while (true) {
            int s = nativeRumbleWait();
            if (v == null) continue;
            if (s == 0) v.cancel();
            else v.vibrate(VibrationEffect.createWaveform(new long[] {1000}, new int[] {Math.max(1, s >> 8)}, 0));
        }
    }

    @Override public IBinder onBind(Intent i) { return binder; }
}
