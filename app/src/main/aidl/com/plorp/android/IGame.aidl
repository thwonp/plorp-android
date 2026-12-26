package com.plorp.android;

import android.view.Surface;

interface IGame {
    /** null: returns when nothing draws to the old one any more. */
    void surface(in Surface surface, int w, int h);
    oneway void background(boolean on);
    oneway void focus(boolean on);
}
