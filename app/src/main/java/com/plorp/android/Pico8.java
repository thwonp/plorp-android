package com.plorp.android;

import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;

/** How native PICO-8's core starts the player's pico8_64: the P8N_ variables it reads, and the wget PICO-8 calls.
 *  A glibc loader from the APK does it, since an app may start a program from its native library folder only. */
final class Pico8 {
    /** In the order they are loaded: the shim's functions go before SDL's and libc's. */
    private static final String[] PRELOAD = {"shim", "sys", "sdl", "m", "dl", "pthread", "c"};

    private Pico8() {}

    /** Before diatom starts. lib: the native library folder, which each install moves. */
    static void prepare(String lib) {
        if (!new File(lib, "libp8ld.so").exists()) return;   // built without the core
        String dir = Paths.FILES + "/pico8", card = Paths.CARD;
        StringBuilder pre = new StringBuilder();
        for (String s : PRELOAD) pre.append(pre.length() > 0 ? ":" : "").append(lib).append("/libp8").append(s).append(".so");
        try {
            Path bin = new File(dir, "bin").toPath(), wget = bin.resolve("wget");
            Files.createDirectories(bin);
            Files.deleteIfExists(wget);
            Files.createSymbolicLink(wget, new File(lib, "libp8wget.so").toPath());
        } catch (IOException e) { Log.w("plorp", "pico8: no wget, so no Splore downloads", e); }
        set("P8N_START", String.join("\t", lib + "/libp8ld.so", "--inhibit-cache", "--preload", pre));
        set("P8N_BIN", dir + "/pico8_64");                   // the launcher's copy: nothing on the card can be run
        set("P8N_EXE", card + "/Bios/pico8_64");             // pico8.dat is looked for beside it
        set("P8N_HOME", card + "/Saves/Pico-8");
        set("P8N_ROOT", card + "/Roms/Pico-8");
        set("P8N_PATH", dir + "/bin");
        set("PD_CACERT", Paths.RES + "/cacert.pem");
        set("LC_ALL", "C");
    }

    private static void set(String name, String value) {
        try { Os.setenv(name, value, true); } catch (ErrnoException e) { Log.w("plorp", name, e); }
        if (BuildConfig.DEBUG) Log.i("plorp", "pico8: " + name + "=" + value.replace('\t', ' '));
    }
}
