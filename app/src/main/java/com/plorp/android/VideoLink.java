package com.plorp.android;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.graphics.PixelFormat;
import android.os.Binder;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Process;
import android.os.RemoteException;
import android.util.Log;
import android.view.Surface;
import android.view.SurfaceControl;
import android.view.SurfaceView;

/** The main process's side of :video: one process a play, and its surface, a
 *  layer over the menus and the game's (GameLink). */
final class VideoLink {
    static final int NONE = 1000, ON = 1001;     // poll's, beside an exit status
    private static final String TAG = "plorp";
    private static final long START_MS = 15_000, STOP_MS = 3000;
    private final Context ctx;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Binder token = new Binder();   // the player ends with it
    private Play play;
    private int state = NONE;
    private boolean background, shown;
    private SurfaceView parent;
    private SurfaceControl layer;
    private Surface surface;
    private int w, h;

    VideoLink(Context c) { ctx = c.getApplicationContext(); }

    /** One process, from the bind to its end. */
    private final class Play implements ServiceConnection {
        final String session;
        IVideo video;
        int pid, rc = -2;                        // -2: it never started
        boolean held, ended;
        boolean seen;                            // not shown yet is not hidden: it may load meanwhile

        Play(String s) { session = s; }

        @Override public void onServiceConnected(ComponentName n, IBinder b) {
            synchronized (VideoLink.this) {
                if (play != this || video != null || ended) return;
                video = IVideo.Stub.asInterface(b);
                try {
                    pid = video.pid();
                    rc = -1;
                    if (surface != null) video.surface(surface, w, h);
                } catch (RemoteException e) { Log.w(TAG, "video", e); }
                hold();
            }
            new Thread(() -> {
                int r = -1;
                try { r = video.run(session, token); }
                catch (RemoteException e) { Log.w(TAG, "video: the player's process died"); }
                synchronized (VideoLink.this) { if (rc == -1) rc = r; end(); }
            }, "video").start();
        }

        /** Its process is gone, and Android knows: the next play gets a new one. */
        @Override public void onServiceDisconnected(ComponentName n) { synchronized (VideoLink.this) { gone(); } }

        void end() {
            if (ended) return;
            ended = true;
            if (pid == 0) pid = Wake.pid(ctx, "video");    // up, but it never answered: not for the next play
            if (pid != 0) Process.killProcess(pid);
            ui.postDelayed(() -> { synchronized (VideoLink.this) { gone(); } }, pid != 0 ? 1000 : 0);
        }

        void gone() {
            if (play != this) return;
            play = null;
            state = rc;
            Bridge.nativeVideoFocusSet(false);
            ctx.unbindService(this);
        }

        void hold() {
            boolean on = background || (seen && !shown);
            if (video == null || on == held) return;
            held = on;
            try { video.hold(on); } catch (RemoteException e) { Log.w(TAG, "video", e); }
        }
    }

    synchronized boolean start(String session) {
        if (state != NONE) return false;
        drop();                                  // the last play's picture
        shown = false;
        place();
        Play p = play = new Play(session);
        state = ON;
        // BIND_IMPORTANT: scheduled like the app in front.
        if (!ctx.bindService(new Intent(ctx, VideoService.class), p, Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT)) {
            p.end();
            return true;
        }
        Wake.watch(ctx, "video", () -> { synchronized (this) { return play == p && p.video == null; } });
        ui.postDelayed(() -> { synchronized (this) { if (play == p && p.video == null) p.end(); } }, START_MS);
        return true;
    }

    /** NONE, ON, or how it ended, once. */
    synchronized int poll() {
        int s = state;
        if (s != ON) state = NONE;
        return s;
    }

    /** The play has its player, or there is none. */
    synchronized boolean there() { return play == null || play.video != null; }

    synchronized void stop() {
        Play p = play;
        if (p == null) return;
        if (p.video == null) { p.rc = 0; p.end(); return; }
        try { p.video.stop(); } catch (RemoteException e) { Log.w(TAG, "video", e); }
        ui.postDelayed(() -> { synchronized (this) { p.end(); } }, STOP_MS);
    }

    synchronized void show(boolean on) {
        shown = on;
        if (layer != null)
            try (SurfaceControl.Transaction t = new SurfaceControl.Transaction()) { t.setVisibility(layer, on).apply(); }
        Bridge.nativeVideoFocusSet(on && play != null);
        Bridge.keepScreenOn(on);
        if (play != null) {
            play.seen |= on;
            play.hold();
        } else if (!on) drop();
    }

    synchronized void background(boolean on) {
        background = on;
        if (play != null) play.hold();
    }

    // ---- its surface: as GameLink's ----

    synchronized void attach(SurfaceView view, int width, int height) {
        parent = view;
        boolean old = layer != null && (w != width || h != height), fresh = old || layer == null;
        if (old) { send(null); drop(); }
        w = width; h = height;
        if (layer == null && play == null) return;
        place();
        if (fresh && surface != null) send(surface);     // also the first, for a play that began behind Home
    }

    private void place() {
        SurfaceControl p = parent == null ? null : parent.getSurfaceControl();
        if (p == null || !p.isValid()) return;
        if (layer == null) {
            layer = new SurfaceControl.Builder().setName("plorp video").setParent(p)
                    .setBufferSize(w, h).setFormat(PixelFormat.RGBA_8888).setOpaque(true).build();
            surface = new Surface(layer);
        }
        try (SurfaceControl.Transaction t = new SurfaceControl.Transaction()) {
            t.reparent(layer, p).setLayer(layer, 2).setVisibility(layer, shown).apply();
        }
    }

    private void drop() {
        if (layer == null) return;
        try (SurfaceControl.Transaction t = new SurfaceControl.Transaction()) { t.reparent(layer, null).apply(); }
        surface.release();
        layer.release();
        surface = null;
        layer = null;
    }

    private void send(Surface s) {
        if (play == null || play.video == null) return;
        try { play.video.surface(s, w, h); } catch (RemoteException e) { Log.w(TAG, "video", e); }
    }
}
