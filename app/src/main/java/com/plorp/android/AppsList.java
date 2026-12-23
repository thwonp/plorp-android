package com.plorp.android;

import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ActivityInfo;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.drawable.Drawable;
import android.provider.Settings;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.text.Collator;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicInteger;

/** PD_FILES/apps: apps.tsv (component, label, icon path, system 0/1) and the icons. */
final class AppsList {
    private static final int ICON = 256;
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();
    static final AtomicInteger generation = new AtomicInteger();
    private static String last = "";

    static void start(Context c) {
        IntentFilter f = new IntentFilter();
        f.addAction(Intent.ACTION_PACKAGE_ADDED);
        f.addAction(Intent.ACTION_PACKAGE_REMOVED);
        f.addAction(Intent.ACTION_PACKAGE_REPLACED);
        f.addAction(Intent.ACTION_PACKAGE_CHANGED);
        f.addDataScheme("package");
        c.registerReceiver(new BroadcastReceiver() {
            @Override public void onReceive(Context x, Intent i) { refresh(x); }
        }, f);
        refresh(c);
    }

    static void refresh(Context c) {
        Context app = c.getApplicationContext();
        worker.execute(() -> {
            try { build(app); } catch (Exception e) { Log.e("plorp", "apps", e); }
        });
    }

    private static void build(Context c) throws IOException {
        PackageManager pm = c.getPackageManager();
        File dir = new File(Paths.FILES, "apps");
        dir.mkdirs();
        List<ResolveInfo> l = new ArrayList<>(pm.queryIntentActivities(
                new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER), 0));
        ResolveInfo settings = pm.resolveActivity(new Intent(Settings.ACTION_SETTINGS), 0);
        boolean have = settings == null;
        for (ResolveInfo r : l) if (!have && r.activityInfo.packageName.equals(settings.activityInfo.packageName)) have = true;
        if (!have) l.add(settings);

        List<String[]> rows = new ArrayList<>();
        Set<String> used = new HashSet<>();
        for (ResolveInfo r : l) {
            ActivityInfo a = r.activityInfo;
            if (a.packageName.equals(c.getPackageName())) continue;
            long when = 0;
            try { when = pm.getPackageInfo(a.packageName, 0).lastUpdateTime; } catch (PackageManager.NameNotFoundException e) { continue; }
            String comp = new ComponentName(a.packageName, a.name).flattenToString();
            String icon = comp.replaceAll("[^A-Za-z0-9._]", "_") + "-" + Long.toString(when / 1000, 36) + ".png";
            File f = new File(dir, icon);
            if (!f.exists()) icon(r.loadIcon(pm), f);
            used.add(icon);
            boolean sys = (a.applicationInfo.flags & ApplicationInfo.FLAG_SYSTEM) != 0;
            String label = String.valueOf(r.loadLabel(pm)).replaceAll("[\\t\\r\\n]+", " ").trim();
            // The launcher's fonts are Latin: a name with no Latin letter (Chinese)
            // would be an empty row, so the package name stands in.
            boolean drawn = label.matches("[ -~]+") || label.codePoints().anyMatch(p -> p < 0x250 && Character.isLetter(p));
            rows.add(new String[] {comp, drawn ? label : a.packageName, f.getPath(), sys ? "1" : "0"});
        }
        Collator col = Collator.getInstance();
        rows.sort((x, y) -> { int d = col.compare(x[1], y[1]); return d != 0 ? d : x[0].compareTo(y[0]); });
        StringBuilder sb = new StringBuilder();
        for (String[] r : rows) sb.append(String.join("\t", r)).append('\n');
        File tsv = new File(dir, "apps.tsv");
        if (sb.toString().equals(last) && tsv.exists()) return;
        write(tsv, sb.toString().getBytes(StandardCharsets.UTF_8));
        last = sb.toString();
        generation.incrementAndGet();
        File[] old = dir.listFiles((d, n) -> n.endsWith(".png") && !used.contains(n));
        if (old != null) for (File f : old) f.delete();
    }

    private static void icon(Drawable d, File f) throws IOException {
        Bitmap b = Bitmap.createBitmap(ICON, ICON, Bitmap.Config.ARGB_8888);
        d.setBounds(0, 0, ICON, ICON);
        d.draw(new Canvas(b));
        File t = new File(f.getPath() + ".part");
        try (FileOutputStream o = new FileOutputStream(t)) { b.compress(Bitmap.CompressFormat.PNG, 100, o); }
        b.recycle();
        t.renameTo(f);
    }

    static void write(File f, byte[] data) throws IOException {
        File t = new File(f.getPath() + ".part");
        try (FileOutputStream o = new FileOutputStream(t)) { o.write(data); }
        if (!t.renameTo(f)) throw new IOException("rename " + f);
    }
}
