package com.plorp.android;

/** docs/architecture.md, "Files". FILES is spelled out: the native code has it as a literal. */
final class Paths {
    static final String FILES = "/data/data/com.plorp.android/files";
    static final String RES = FILES + "/res";
    static final String USERDATA = FILES + "/userdata/android";
    static final String CARD = "/storage/emulated/0/plorp";
    static final String BUILD = "build: " + BuildConfig.VERSION_NAME + " " + BuildConfig.BUILD_TYPE + ", " + BuildConfig.REVS;
    private Paths() {}
}
