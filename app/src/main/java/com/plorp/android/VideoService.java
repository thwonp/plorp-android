package com.plorp.android;

import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Process;
import android.os.RemoteException;
import android.util.Log;
import android.view.Surface;

/** The :video process: plorpOS's video player, for one play. The main process (VideoLink) ends the process after it. */
public class VideoService extends Service {
    static { System.loadLibrary("mpv"); System.loadLibrary("video"); }

    private static native int nativeRun(String session, String input, String fonts, String log);
    private static native void nativeSurface(Surface s, int w, int h);
    private static native void nativeHold(boolean on);
    private static native void nativeStop();
    private static native void nativeFocusLost();
    private static native void nativeUnplugged();

    private static final Handler ui = new Handler(Looper.getMainLooper());
    private static AudioManager audio;
    private static AudioFocusRequest focus;

    private final IVideo.Stub binder = new IVideo.Stub() {
        @Override public int pid() { return Process.myPid(); }
        @Override public void surface(Surface s, int w, int h) {
            nativeSurface(s, w, h);
            if (s != null) s.release();
        }
        @Override public int run(String session, IBinder app) {
            // The launcher is gone: the place is written, and nothing plays on without a screen.
            try { app.linkToDeath(VideoService::nativeStop, 0); }
            catch (RemoteException e) { return 1; }
            int rc = nativeRun(session, Paths.FILES + "/run/video.shm", Paths.RES, Paths.USERDATA + "/logs/launcher.log");
            ui.post(() -> audio.abandonAudioFocusRequest(focus));
            ui.postDelayed(() -> Process.killProcess(Process.myPid()), 1500);    // VideoLink does it at once
            return rc;
        }
        @Override public void hold(boolean on) { nativeHold(on); }
        @Override public void stop() { nativeStop(); }
    };

    /** From the player's thread, when it is to be heard. */
    @SuppressWarnings("unused")
    private static boolean focusTake() {
        return audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
    }

    @Override public void onCreate() {
        super.onCreate();
        audio = getSystemService(AudioManager.class);
        // Any loss but one that only ducks (Android does that itself) is a pause, and it stays paused, as on plorpOS.
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA)
                        .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build())
                .setOnAudioFocusChangeListener(change -> {
                    Log.i("plorp", "video: audio focus " + change);
                    if (change == AudioManager.AUDIOFOCUS_LOSS || change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) nativeFocusLost();
                }, ui).build();
        registerReceiver(new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent i) { nativeUnplugged(); }
        }, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
    }

    @Override public IBinder onBind(Intent i) { return binder; }
}
