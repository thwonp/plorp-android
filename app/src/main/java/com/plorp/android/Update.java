package com.plorp.android;

import android.app.Activity;
import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.File;
import java.io.FileNotFoundException;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Set;

/** plorp's own update, downloaded and compared with GitHub's SHA-256 by the launcher (ota.c): the last checks, and Android's
 *  installer. As a provider it gives the installer that one file, and nobody else anything: not exported, one grant at a time. */
public class Update extends ContentProvider {
    private static final String TAG = "plorp";
    private static final File FILE = new File(Paths.FILES, "run/plorp-update.apk");      // ota.h's OTA_APK
    private static final Uri URI = Uri.parse("content://com.plorp.android.update/plorp.apk");
    private static final String TYPE = "application/vnd.android.package-archive";
    static final int REQUEST = 9002;
    static volatile boolean open;

    /** pd_update. Android checks all of this again: here so that the player reads what is wrong. */
    @SuppressWarnings("deprecation")
    static int check(Context c) {
        PackageManager pm = c.getPackageManager();
        // Both flags: some versions fill in signingInfo for a file only with the old one.
        PackageInfo n = pm.getPackageArchiveInfo(FILE.getPath(), PackageManager.GET_SIGNING_CERTIFICATES | PackageManager.GET_SIGNATURES), o;
        try { o = pm.getPackageInfo(c.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES); }
        catch (PackageManager.NameNotFoundException e) { throw new IllegalStateException(e); }
        int r = 0;
        if (n == null) r = 1;
        else if (!c.getPackageName().equals(n.packageName) || n.getLongVersionCode() <= o.getLongVersionCode()) r = 2;
        else if (signers(n).isEmpty() || !signers(n).equals(signers(o))) r = 3;
        Log.i(TAG, "update: " + (n == null ? "unreadable" : n.packageName + " " + n.getLongVersionCode()) + ", check " + r);
        return r;
    }

    @SuppressWarnings("deprecation")
    private static Set<Signature> signers(PackageInfo p) {
        Signature[] s = p.signingInfo != null ? p.signingInfo.getApkContentsSigners() : p.signatures;
        return s == null ? new HashSet<>() : new HashSet<>(Arrays.asList(s));
    }

    static boolean open(Activity a) {
        open = true;
        a.runOnUiThread(() -> {
            try {
                a.startActivityForResult(new Intent(Intent.ACTION_VIEW).setDataAndType(URI, TYPE)
                        .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), REQUEST);
            } catch (RuntimeException e) { Log.w(TAG, "no installer", e); open = false; }
        });
        return true;
    }

    // ---- the provider ----

    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri u) { return TYPE; }

    @Override public ParcelFileDescriptor openFile(Uri u, String mode) throws FileNotFoundException {
        if (!URI.equals(u) || !"r".equals(mode)) throw new FileNotFoundException(u.toString());
        return ParcelFileDescriptor.open(FILE, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) {
        MatrixCursor c = new MatrixCursor(new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE});
        c.addRow(new Object[] {"plorp.apk", FILE.length()});
        return c;
    }

    @Override public Uri insert(Uri u, ContentValues v) { return null; }
    @Override public int delete(Uri u, String s, String[] a) { return 0; }
    @Override public int update(Uri u, ContentValues v, String s, String[] a) { return 0; }
}
