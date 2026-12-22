/* SPDX-License-Identifier: MIT */
package com.plorp.android.muse;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.ServiceConnection;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.Icon;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.net.wifi.WifiManager;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.Process;
import android.util.Log;

import com.plorp.android.KeepAliveService;
import com.plorp.android.LaunchActivity;
import com.plorp.android.R;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.util.Objects;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Muse, the music player, in the :muse process. The player is libmuse.so and
 * talks to the launcher over muse.sock; this gives it what Android wants of a
 * player: a foreground service, a media session, audio focus and wake locks.
 * Muse says what it is doing through onNative, on every change.
 */
public final class MuseService extends Service {
    private static final String TAG = "muse";
    private static final String CHANNEL = "muse";
    private static final int NOTE = 1;
    private static final int STOPPED = 0, PLAYING = 1, PAUSED = 2;
    /** Paused this long, the locks go. */
    private static final long PAUSED_MS = 3000;
    /** Between two tracks Muse is stopped, for as long as a stream takes to open
     *  (10 s without an answer, and a second try). Leaving the foreground there
     *  would end the music: Android 12 lets no service back in from behind. */
    private static final long STOPPED_MS = 40000;
    /** Paused or stopped this long, the service and its process go. */
    private static final long IDLE_MS = 10 * 60 * 1000;

    static { System.loadLibrary("muse"); }

    private static native void nativeStart(String caFile);
    private static native void nativeCommand(String line);
    private static native void nativeDuck(boolean on);
    private static native String nativeCover(byte[] path, String base);

    private static final Handler ui = new Handler(Looper.getMainLooper());
    private static MuseService me;
    private static boolean started;

    private static final class Now {
        int state;
        byte[] rawPath;
        String path = "", title = "", artist = "", album = "", art = "";
        double at, len, speed = 1;
        boolean book, next;
    }

    private Now now = new Now();
    private MediaSession session;
    private AudioManager audio;
    private AudioFocusRequest focus;
    /** losing: focus went and Muse has not said "paused" yet. What it says
     *  meanwhile is from before, and is no reason to take the focus back. */
    private boolean losing;
    private boolean hasFocus, resumeOnGain, foreground, noisyOn, kept;
    private PowerManager.WakeLock wake;
    private WifiManager.WifiLock wifi;
    private final ExecutorService artLoader = Executors.newSingleThreadExecutor();
    private Bitmap art;

    /** From Muse's thread. */
    @SuppressWarnings("unused")
    private static void onNative(int state, byte[] path, byte[] title, byte[] artist, byte[] album, byte[] art,
                                 double at, double len, double speed, boolean book, boolean next) {
        Now n = new Now();
        n.state = state;
        n.rawPath = path;
        n.path = new String(path, StandardCharsets.UTF_8);
        n.title = new String(title, StandardCharsets.UTF_8);
        n.artist = new String(artist, StandardCharsets.UTF_8);
        n.album = new String(album, StandardCharsets.UTF_8);
        n.art = new String(art, StandardCharsets.UTF_8);
        n.at = at;
        n.len = len;
        n.speed = speed;
        n.book = book;
        n.next = next;
        ui.post(() -> { if (me != null) me.changed(n); });
    }

    @Override
    public void onCreate() {
        super.onCreate();
        me = this;
        audio = getSystemService(AudioManager.class);
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(new AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_MEDIA)
                        .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setOnAudioFocusChangeListener(this::focusChanged, ui)
                .build();
        wake = getSystemService(PowerManager.class)
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "plorp:muse");
        wake.setReferenceCounted(false);
        wifi = getApplicationContext().getSystemService(WifiManager.class)
                .createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "plorp:muse");
        wifi.setReferenceCounted(false);

        NotificationChannel ch = new NotificationChannel(CHANNEL, "Muse+", NotificationManager.IMPORTANCE_LOW);
        ch.setShowBadge(false);
        getSystemService(NotificationManager.class).createNotificationChannel(ch);

        session = new MediaSession(this, "Muse+");
        session.setCallback(controls, ui);
        session.setSessionActivity(openApp());

        if (!started) {
            started = true;
            File run = new File(getFilesDir(), "run");
            if (!run.isDirectory() && !run.mkdirs()) Log.e(TAG, "cannot make " + run);
            nativeStart(new File(getFilesDir(), "res/cacert.pem").getPath());
        }
        ui.postDelayed(idle, IDLE_MS);
    }

    @Override
    public int onStartCommand(Intent i, int flags, int id) {
        String a = i != null ? i.getAction() : null;
        if (a != null) switch (a) {
            case "play":  controls.onPlay(); break;
            case "pause": controls.onPause(); break;
            case "next":  controls.onSkipToNext(); break;
            case "prev":  controls.onSkipToPrevious(); break;
        }
        return START_NOT_STICKY;
    }

    @Override
    public IBinder onBind(Intent i) { return null; }

    /** The player is a thread that never ends: the process goes with the service. */
    @Override
    public void onDestroy() {
        Log.i(TAG, "service ends");
        release();
        audio.abandonAudioFocusRequest(focus);
        session.release();
        super.onDestroy();
        Process.killProcess(Process.myPid());
    }

    private final MediaSession.Callback controls = new MediaSession.Callback() {
        @Override public void onPlay() {
            resumeOnGain = losing = false;
            nativeCommand(now.state == PAUSED ? "RESUME" : "SKIP\tby=0");
        }
        @Override public void onPause() { resumeOnGain = false; nativeCommand("PAUSE"); }
        @Override public void onStop() { resumeOnGain = false; nativeCommand("STOP"); }
        @Override public void onSkipToNext() { nativeCommand("SKIP\tby=1"); }
        @Override public void onSkipToPrevious() { nativeCommand("SKIP\tby=-1"); }
        @Override public void onSeekTo(long ms) { nativeCommand("SEEK\tat=" + ms / 1000.0); }
    };

    private void focusChanged(int change) {
        Log.i(TAG, "audio focus " + change);
        switch (change) {
            case AudioManager.AUDIOFOCUS_GAIN:
                hasFocus = true;
                losing = false;
                nativeDuck(false);
                if (resumeOnGain) nativeCommand("RESUME");
                resumeOnGain = false;
                break;
            case AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK:
                nativeDuck(true);
                break;
            case AudioManager.AUDIOFOCUS_LOSS_TRANSIENT:
                hasFocus = false;
                if (now.state == PLAYING) { resumeOnGain = losing = true; nativeCommand("PAUSE"); }
                break;
            case AudioManager.AUDIOFOCUS_LOSS:
                hasFocus = false;
                resumeOnGain = false;
                losing = now.state == PLAYING;
                nativeDuck(false);
                nativeCommand("PAUSE");
                break;
        }
    }

    /** Headphones pulled out: the album does not go on from the speaker. */
    private final BroadcastReceiver noisy = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            Log.i(TAG, "output unplugged, pausing");
            controls.onPause();
        }
    };

    /** Keeps the launcher's process running: it feeds Muse the next track. */
    private final ServiceConnection keep = new ServiceConnection() {
        @Override public void onServiceConnected(ComponentName n, IBinder b) { }
        @Override public void onServiceDisconnected(ComponentName n) { }
    };

    private void changed(Now n) {
        Now was = now;
        now = n;
        if (!n.path.equals(was.path) || !n.art.equals(was.art)) loadArt(n);
        if (!n.path.equals(was.path) || !n.title.equals(was.title) || !n.artist.equals(was.artist)
                || !n.album.equals(was.album) || n.len != was.len)
            showMetadata();
        showState();
        ui.removeCallbacks(rest);
        ui.removeCallbacks(idle);
        if (n.state == PAUSED) losing = false;
        if (n.state == PLAYING) {
            if (losing) {                       /* or a track that began as the PAUSE went out */
                nativeCommand("PAUSE");
                return;
            }
            if (!hasFocus) {
                hasFocus = audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
                if (!hasFocus) {
                    Log.i(TAG, "no audio focus, pausing");
                    nativeCommand("PAUSE");
                    return;
                }
                resumeOnGain = false;           /* what an earlier loss left behind */
                nativeDuck(false);
            }
            acquire();
            session.setActive(true);
        } else {
            ui.postDelayed(rest, n.state == PAUSED ? PAUSED_MS : STOPPED_MS);
            ui.postDelayed(idle, IDLE_MS);
        }
        if (n.state == PLAYING || foreground) showNotification();
    }

    private void acquire() {
        if (!wake.isHeld()) wake.acquire();
        if (now.path.contains("://")) { if (!wifi.isHeld()) wifi.acquire(); }
        else if (wifi.isHeld()) wifi.release();
        if (!noisyOn) {
            registerReceiver(noisy, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
            noisyOn = true;
        }
        if (!kept) kept = bindService(new Intent(this, KeepAliveService.class), keep, BIND_AUTO_CREATE);
    }

    private void release() {
        if (wake.isHeld()) wake.release();
        if (wifi.isHeld()) wifi.release();
        if (noisyOn) { unregisterReceiver(noisy); noisyOn = false; }
        if (kept) { unbindService(keep); kept = false; }
    }

    private final Runnable rest = () -> {
        release();
        if (now.state == STOPPED) leaveForeground();
    };

    private final Runnable idle = () -> {
        leaveForeground();
        stopSelf();
    };

    private void leaveForeground() {
        stopForeground(true);
        foreground = false;
        session.setActive(false);
        audio.abandonAudioFocusRequest(focus);
        hasFocus = resumeOnGain = losing = false;
    }

    private void showMetadata() {
        MediaMetadata.Builder b = new MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, now.title)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, now.artist)
                .putString(MediaMetadata.METADATA_KEY_ALBUM, now.album)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, now.len > 0 ? (long) (now.len * 1000) : -1);
        if (art != null) b.putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, art);
        session.setMetadata(b.build());
    }

    private void showState() {
        int s = now.state == PLAYING ? PlaybackState.STATE_PLAYING
                : now.state == PAUSED ? PlaybackState.STATE_PAUSED : PlaybackState.STATE_STOPPED;
        long can = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE
                | PlaybackState.ACTION_STOP | PlaybackState.ACTION_SEEK_TO | PlaybackState.ACTION_SKIP_TO_PREVIOUS;
        if (now.next) can |= PlaybackState.ACTION_SKIP_TO_NEXT;
        session.setPlaybackState(new PlaybackState.Builder().setActions(can)
                .setState(s, (long) (now.at * 1000), now.state == PLAYING ? (float) now.speed : 0f).build());
    }

    private PendingIntent openApp() {
        return PendingIntent.getActivity(this, 0, new Intent(this, LaunchActivity.class), PendingIntent.FLAG_IMMUTABLE);
    }

    private Notification.Action button(int icon, String name, String action) {
        PendingIntent p = PendingIntent.getService(this, 0,
                new Intent(this, MuseService.class).setAction(action), PendingIntent.FLAG_IMMUTABLE);
        return new Notification.Action.Builder(Icon.createWithResource(this, icon), name, p).build();
    }

    private void showNotification() {
        boolean on = now.state == PLAYING;
        Notification.Builder b = new Notification.Builder(this, CHANNEL)
                .setSmallIcon(R.drawable.ic_muse)
                .setContentTitle(now.title)
                .setContentText(now.artist)
                .setSubText(now.album.isEmpty() ? null : now.album)
                .setLargeIcon(art)
                .setContentIntent(openApp())
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setCategory(Notification.CATEGORY_TRANSPORT)
                .setShowWhen(false)
                .setOnlyAlertOnce(true)
                .addAction(button(android.R.drawable.ic_media_previous, "Previous", "prev"))
                .addAction(on ? button(android.R.drawable.ic_media_pause, "Pause", "pause")
                              : button(android.R.drawable.ic_media_play, "Play", "play"))
                .addAction(button(android.R.drawable.ic_media_next, "Next", "next"))
                .setStyle(new Notification.MediaStyle().setMediaSession(session.getSessionToken())
                        .setShowActionsInCompactView(0, 1, 2));
        try {
            startForeground(NOTE, b.build());
            foreground = true;
        } catch (IllegalStateException e) {      /* started from behind another app (Android 12) */
            Log.w(TAG, "not in the foreground: " + e.getMessage());
        }
    }

    private void loadArt(Now n) {
        artLoader.execute(() -> {
            Bitmap b = findArt(n);
            ui.post(() -> {
                if (!Objects.equals(n.path, now.path)) return;
                if (b == null && art == null) return;
                art = b;
                showMetadata();
                if (foreground) showNotification();
            });
        });
    }

    /** The launcher's cover for it, then the file's own picture, then its folder's. */
    private Bitmap findArt(Now n) {
        Bitmap b = n.art.isEmpty() ? null : decode(n.art);
        if (b != null || n.path.isEmpty() || n.path.contains("://")) return b;
        String own = nativeCover(n.rawPath, new File(getFilesDir(), "run/muse-art").getPath());
        if (own != null && (b = decode(own)) != null) return b;
        File dir = new File(n.path).getParentFile();
        if (dir == null || dir.getParentFile() == null) return null;
        String side = new File(dir.getParentFile(), ".media/" + dir.getName()).getPath();
        for (String f : new String[] { side + ".jpg", side + ".png", dir + "/cover.jpg", dir + "/folder.jpg" })
            if (new File(f).isFile() && (b = decode(f)) != null) return b;
        return null;
    }

    private static Bitmap decode(String file) {
        BitmapFactory.Options o = new BitmapFactory.Options();
        o.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(file, o);
        o.inSampleSize = 1;
        while (Math.min(o.outWidth, o.outHeight) / (o.inSampleSize * 2) >= 320) o.inSampleSize *= 2;
        o.inJustDecodeBounds = false;
        return BitmapFactory.decodeFile(file, o);
    }
}
