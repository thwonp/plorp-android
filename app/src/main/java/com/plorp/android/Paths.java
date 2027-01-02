package com.plorp.android;

import android.os.Build;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

/** docs/architecture.md, "Files". FILES is spelled out: the native code has it as a literal. */
final class Paths {
    static final String FILES = "/data/data/com.plorp.android/files";
    static final String RES = FILES + "/res";
    static final String CORES = FILES + "/cores"; // tortos.elf downloads them here
    static final String USERDATA = FILES + "/userdata/android";
    static final String BUILD = "build: " + BuildConfig.VERSION_NAME + " " + BuildConfig.BUILD_TYPE + ", " + BuildConfig.REVS
            + ", " + Build.MANUFACTURER + " " + Build.MODEL + ", Android " + Build.VERSION.RELEASE;
    /** The plorp folder: Roms, Saves and the rest. The player's choice, kept in CHOICE; a change restarts us. */
    static final String CARD;
    static final File CHOICE = new File(FILES, "folder");
    static {
        String c = "";
        try { c = new String(Files.readAllBytes(CHOICE.toPath()), StandardCharsets.UTF_8); }
        catch (IOException e) { /* never chosen */ }
        CARD = c.startsWith("/") ? c : "/storage/emulated/0/plorp";
    }
    private Paths() {}
}
