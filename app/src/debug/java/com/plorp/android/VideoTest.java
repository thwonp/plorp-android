package com.plorp.android;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

/** Plays a video without the launcher's screens, in a debug build, with plorp in front:
 *    am broadcast -n com.plorp.android/.VideoTest -a start --es session 'url=/sdcard/a.mkv|title=A|start_ms=0'
 *    am broadcast -n com.plorp.android/.VideoTest -a stop | show | hide | caps | muse (its process up) | focus (another app takes the sound for 2 s)
 *    ... -a freeze --es how l | c | w (MediaCodec gets nowhere | does not come back | nor lets the window go on) | sound --es how off | on (no device opens)
 *  The session's lines (src/video/session.h) are parted by "|"; `status` is added. logcat -s VideoTest. */
public class VideoTest extends BroadcastReceiver {
    private static final String TAG = "VideoTest", RUN = Paths.FILES + "/run/";

    @Override public void onReceive(Context c, Intent i) {
        String a = String.valueOf(i.getAction());
        switch (a) {
            case "start": start(i.getStringExtra("session")); break;
            case "stop":  Bridge.videoStop(); break;
            case "show":  Bridge.videoShow(true); break;
            case "hide":  Bridge.videoShow(false); break;
            case "caps":  Log.i(TAG, "tallest H.264 " + Bridge.videoCap(0)); break;
            case "focus": focus(c); break;
            case "freeze":
                if ("w".equals(i.getStringExtra("how"))) switchFile("debug-window", "w");
                else switchFile("debug-decoder", i.getStringExtra("how"));
                break;
            case "sound": switchFile("debug-sound", "off".equals(i.getStringExtra("how")) ? "off" : null); break;
            case "muse":  Bridge.museServiceStart(); break;
            default:      Log.w(TAG, "what is " + a);
        }
    }

    private static void switchFile(String name, String text) {
        if (text != null) write(name, text); else new File(RUN + name).delete();
    }

    private static void focus(Context c) {
        AudioManager m = c.getApplicationContext().getSystemService(AudioManager.class);
        AudioFocusRequest f = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT).setOnAudioFocusChangeListener(x -> {}).build();
        Log.i(TAG, "focus " + m.requestAudioFocus(f));
        new Handler(Looper.getMainLooper()).postDelayed(() -> m.abandonAudioFocusRequest(f), 2000);
    }

    private static void write(String name, String text) {
        try { Files.write(new File(RUN + name).toPath(), text.getBytes(StandardCharsets.UTF_8)); }
        catch (IOException e) { Log.e(TAG, name, e); }
    }

    private static String status() {
        try { return new String(Files.readAllBytes(new File(RUN + "video-status").toPath()), StandardCharsets.UTF_8).replace('\n', ' '); }
        catch (IOException e) { return "no status"; }
    }

    private static void start(String session) {
        write("video-session", session.replace('|', '\n') + (session.contains("|ca=") ? "" : "\nca=" + Paths.RES + "/cacert.pem") + "\nstatus=" + RUN + "video-status\n");
        new File(RUN + "video-status").delete();
        write("debug-video", "");                  // MainActivity: the keys are the player's alone
        long t0 = SystemClock.elapsedRealtime();
        if (!Bridge.videoStart(RUN + "video-session")) { Log.w(TAG, "not started"); return; }
        Bridge.videoShow(true);
        new Thread(() -> {
            String was = "";
            int rc;
            while ((rc = Bridge.videoPoll()) == VideoLink.ON) {
                String s = status(), state = s.split(" ")[0];
                if (!state.equals(was)) Log.i(TAG, (SystemClock.elapsedRealtime() - t0) + " ms: " + s);
                was = state;
                SystemClock.sleep(50);
            }
            Log.i(TAG, (SystemClock.elapsedRealtime() - t0) + " ms: over, rc " + rc + ": " + status());
            Bridge.videoShow(false);
            new File(RUN + "debug-video").delete();
        }, TAG).start();
    }
}
