package com.plorp.android;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.graphics.PixelFormat;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.RemoteException;
import android.os.SystemClock;
import android.util.Log;
import android.view.Surface;
import android.view.SurfaceControl;
import android.view.SurfaceView;

import java.util.concurrent.ExecutionException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/** The main process's side of :game: keeps GameService bound, and owns the
 *  game's surface. That surface is a SurfaceControl, a child of SDL's
 *  SurfaceView one layer above its picture. Switching between menu and game
 *  is one visibility transaction: neither surface is destroyed or resized. */
final class GameLink implements ServiceConnection {
    private static final String TAG = "plorp";
    private final Context ctx;
    private final Handler ui = new Handler(Looper.getMainLooper());
    // surface() waits for :game, for ever if that is frozen: never on the UI thread or under this lock.
    private final ExecutorService calls = Executors.newSingleThreadExecutor();
    private IGame game;
    private boolean bound, background, focus = true;
    private SurfaceView parent;
    private SurfaceControl layer;
    private Surface surface;
    private int w, h;
    private boolean shown;
    volatile long keyTime;               // the last key-down, for the log line in show()
    private long lastBind;
    private int quick;                   // binds that died within 10 s

    GameLink(Context c) { ctx = c.getApplicationContext(); }

    synchronized boolean start() {
        if (bound) {
            // Android drops a process that does not attach within 10 s, and neither starts another nor tells us.
            if (game != null || SystemClock.uptimeMillis() - lastBind < 6000 || Wake.up(ctx, "game")) return true;
            Log.w(TAG, "no :game process, binding again");
            ctx.unbindService(this);
            bound = false;
        }
        lastBind = SystemClock.uptimeMillis();
        Wake.watch(ctx, "game");
        if (Bridge.debugSwitch("no-game-bind")) {       // tests Wake: bind once the provider has started :game
            ui.postDelayed(() -> { bound = bind(); }, 5000);
            return bound = true;
        }
        return bound = bind();
    }

    private boolean bind() {
        // BIND_IMPORTANT: :game is scheduled like the app in front.
        return ctx.bindService(new Intent(ctx, GameService.class), this,
                Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT);
    }

    synchronized boolean up() { return game != null; }

    @Override public synchronized void onServiceConnected(ComponentName n, IBinder b) {
        game = IGame.Stub.asInterface(b);
        try {
            if (surface != null) send(surface);
            // Either way round: a :game that outlived us was told something else.
            game.background(background);
            game.focus(focus);
        } catch (RemoteException e) { Log.w(TAG, "game", e); }
    }

    /** It crashed, or ended itself. Android would restart it after a second or
     *  more; binding anew does it at once. */
    @Override public synchronized void onServiceDisconnected(ComponentName n) {
        game = null;
        // The dead process still counts as connected to the old surface for a while.
        drop();
        shown = false;
        place();
        if (!bound) return;
        ctx.unbindService(this);
        bound = false;
        quick = SystemClock.uptimeMillis() - lastBind < 10_000 ? quick + 1 : 0;
        ui.postDelayed(this::start, quick > 3 ? 5000 : 0);
    }

    /** SDL's surface is there, new or resized. */
    synchronized void attach(SurfaceView view, int width, int height) {
        parent = view;
        if (layer != null && (w != width || h != height)) { send(null); drop(); }
        w = width; h = height;
        boolean fresh = layer == null;
        place();
        if (fresh) send(surface);
    }

    /** The layer above SDL's picture, made if there is none. */
    private void place() {
        SurfaceControl p = parent == null ? null : parent.getSurfaceControl();
        if (p == null || !p.isValid()) return;
        if (layer == null) {
            layer = new SurfaceControl.Builder().setName("plorp game").setParent(p)
                    .setBufferSize(w, h).setFormat(PixelFormat.RGBA_8888).setOpaque(true).build();
            surface = new Surface(layer);
        }
        try (SurfaceControl.Transaction t = new SurfaceControl.Transaction()) {
            t.reparent(layer, p).setLayer(layer, 1).setVisibility(layer, shown).apply();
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
        if (game == null || (s == null && surface == null)) return;
        IGame g = game;
        int sw = w, sh = h;
        Future<?> f = calls.submit(() -> {
            try { g.surface(s, sw, sh); } catch (RemoteException | RuntimeException e) { Log.w(TAG, "game", e); }
        });
        if (s != null) return;
        // The old surface goes next: a game that runs lets go of it first.
        try { f.get(1, TimeUnit.SECONDS); }
        catch (TimeoutException e) { Log.w(TAG, "game: no answer, its surface goes anyway"); }
        catch (ExecutionException | InterruptedException e) { Log.w(TAG, "game", e); }
    }

    synchronized void show(boolean on) {
        shown = on;
        if (layer == null) return;
        try (SurfaceControl.Transaction t = new SurfaceControl.Transaction()) {
            t.setVisibility(layer, on);
            long key = keyTime, asked = SystemClock.uptimeMillis() - key;
            if (Build.VERSION.SDK_INT >= 33) Committed.log(t, on, key, asked);
            else Log.i(TAG, (on ? "game" : "menu") + " on top: asked " + asked + " ms after the last key");
            t.apply();
        }
    }

    synchronized void background(boolean on) {
        background = on;
        if (game == null) return;
        try { game.background(on); } catch (RemoteException e) { Log.w(TAG, "game", e); }
    }

    synchronized void focus(boolean on) {
        focus = on;
        if (game == null) return;
        try { game.focus(on); } catch (RemoteException e) { Log.w(TAG, "game", e); }
    }

    /** Apart, because Android 12 has not got the listener's class. */
    private static final class Committed {
        static void log(SurfaceControl.Transaction t, boolean on, long key, long asked) {
            t.addTransactionCommittedListener(Runnable::run, () -> Log.i(TAG, (on ? "game" : "menu") + " on top: asked "
                    + asked + " ms after the last key, on its way to the panel at " + (SystemClock.uptimeMillis() - key)));
        }
    }
}
